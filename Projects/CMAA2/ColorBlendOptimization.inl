#include <map>
#include <cmath>

// Paired harness (same process, same timeline): native T2X, the selected route and case 19
// (velocity in the edge pass), each with Original and Adaptive SMAA, with camera/depth
// reprojection On, plus native T2X and the selected route with reprojection Off
// (no-reprojection ablations O/A-T2X and O/A-ET2X). Case 19 exists only with reprojection.
// Every Adaptive mode also runs with the data-derived Ultra tiers (experiment/adaptive-tier-validation)
// beside the shipped tiers, in the same process: +Tier05 (0.5% per finalDelta band) and +Tier1p (1%).
// +Tier1pRGBA8 (experiment/adaptive-tier-cost-reduction) runs the 1% tiers with the tier in an RGBA8 edge
// target instead of the separate R8 tier target (EdgeFormat 4); its output must equal +Tier1p.
//   Capture:   RGB PNG for every frame of every mode (no diagnostics).
//   ReferenceCapture: supersample spatial reference proxy on the same 240-frame timeline.
//   Smoke/Benchmark: GPU timing, PNG/query/readback/pass timers Off.
class BenchItemColorBlendOptimization : public AutoBenchToolWorkItem {
public:
    enum class Phase {Capture, Smoke, Benchmark, Reference};
private:
    using Route=vaSMAAWrapper::TemporalRoute;
    using Research=vaSMAAWrapper::AdaptiveResearch;
    enum class Tiers {Shipped, Tier05, Tier1p, Tier1pRGBA8};
    struct Mode {const char *name; Route route; bool adaptive; bool reprojection=true; Tiers tiers=Tiers::Shipped;};
    // Shipped tiers: finalDelta < 0.1: 4/3 steps, < 1/3: 8/8, else Ultra 32/16. Data-derived Ultra tiers
    // (Docs/Adaptive-Tier-Validation), bounds 19.5/255 and 51.5/255, diagonal 16 in every tier:
    // Tier05 orthogonal 5/12/24, Tier1p 3/8/20. None clears the tier target (default since 6e87915).
    static Research ResearchFor(const Mode& c) {
        Research r;
        if(c.tiers!=Tiers::Shipped){r.T1=0.0764705882f;r.T2=0.201960784f;r.Diag0=16;r.Diag1=16;}
        if(c.tiers==Tiers::Tier05){r.Steps0=5;r.Steps1=12;r.MaxSteps=24;}
        if(c.tiers==Tiers::Tier1p||c.tiers==Tiers::Tier1pRGBA8){r.Steps0=3;r.Steps1=8;r.MaxSteps=20;}
        if(c.tiers==Tiers::Tier1pRGBA8)r.EdgeFormat=4;  // SMAAEdgeFormat::RGBA8Tier
        return r;
    }
    std::vector<Mode> m_modes;
    Phase m_phase;
    bool m_minecraft,m_started=false,m_done=false,m_failed=false,m_rendered=false;
    int m_slot=0,m_frame=-60,m_run=0,m_measureFrames,m_repeats;
    double m_until=0,m_lastProgress=0,m_lastTick=0;
    std::wstring m_output;
    std::map<std::string,std::vector<double>> m_samples;
    bool Capturing() const {return m_phase==Phase::Capture||m_phase==Phase::Reference;}
    bool Reference() const {return m_phase==Phase::Reference;}
    Mode Current() const {return m_modes[m_run%2?m_modes.size()-1-m_slot:m_slot];}
    void Configure() {
        const auto c=Current();auto s=m_parent.GetSMAA();
        s->CleanupTemporaryResources();
        // The application derives the reprojection flag from the AA type every frame.
        m_parent.Settings().CurrentAAOption=Reference()?CMAA2Sample::AAType::SuperSampleReference:c.reprojection?CMAA2Sample::AAType::SMAA_T2x_Reprojected:CMAA2Sample::AAType::SMAA_T2x;
        if(!Reference()){s->SetAdaptiveResearch(ResearchFor(c));s->ApplyTemporalRoute(c.route,c.adaptive,c.reprojection);}
        s->ResetTemporalHistory();m_frame=Capturing()?-60:-300;
        m_samples.clear();m_rendered=false;m_lastProgress=m_lastTick=m_parent.GetApplication().GetTimeFromStart();
    }
    std::wstring Prefix() const {
        const auto dir=m_output+vaStringTools::SimpleWiden(Current().name)+L"/";
        vaFileTools::EnsureDirectoryExists(dir);
        return dir+vaStringTools::SimpleWiden(vaStringTools::Format("frame_%05d",m_frame));
    }
    static double Time(const char *name) {
        auto p=vaProfiler::GetInstancePtr();auto n=p?p->FindNode(name):nullptr;
        return n?n->GetFrameLastTotalTimeGPU()*1000.0:0;
    }
    void Summarize(AutoBenchTool& tool,const std::string& metric,std::vector<double> v) {
        // "@still"/"@moving" metrics hold one half of the 240-frame timeline each.
        const size_t expected=metric.find('@')==std::string::npos?size_t(m_measureFrames):size_t(m_measureFrames/2);
        if(v.size()!=expected){m_failed=true;return;}
        double mean=0;for(double x:v)mean+=x;mean/=v.size();std::sort(v.begin(),v.end());
        double variance=0;for(double x:v)variance+=(x-mean)*(x-mean);variance/=v.size();
        const size_t tail=std::max(size_t(1),v.size()/100);double tailMean=0;
        for(size_t i=v.size()-tail;i<v.size();++i)tailMean+=v[i];tailMean/=tail;
        tool.ReportAddRowValues({"timing",Current().name,std::to_string(m_run),metric,std::to_string(v.size()),
            vaStringTools::Format("%.9f",mean),vaStringTools::Format("%.9f",v[(v.size()-1)/2]),
            vaStringTools::Format("%.9f",v[size_t((v.size()-1)*.95)]),vaStringTools::Format("%.9f",v[size_t((v.size()-1)*.99)]),
            vaStringTools::Format("%.9f",sqrt(variance)),vaStringTools::Format("%.9f",tailMean>0?1000/tailMean:0)});
    }
    void Finish(AutoBenchTool& tool) {
        tool.ReportAddText(m_failed?"Aggregate: FAIL\r\n":"Aggregate: PASS\r\n");tool.ReportFinish();
        m_done=true;const_cast<vaApplicationBase&>(m_parent.GetApplication()).Quit();
    }
public:
    BenchItemColorBlendOptimization(CMAA2Sample& parent,Phase phase,bool minecraft,std::wstring output):
        AutoBenchToolWorkItem(parent),m_phase(phase),m_minecraft(minecraft),
        m_measureFrames(phase==Phase::Smoke?240:4800),m_repeats(phase==Phase::Smoke?1:6),m_output(output) {
        if(phase==Phase::Reference){m_modes.push_back({"SS-Reference",Route::NativeT2XR,false});return;}
        m_modes.push_back({"O-T2X-R",Route::NativeT2XR,false});
        m_modes.push_back({"ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha",Route::Selected,false});
        m_modes.push_back({"ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha+VelocityInEdge",Route::SelectedVelocityInEdge,false});
        m_modes.push_back({"A-T2X-R",Route::NativeT2XR,true});
        m_modes.push_back({"A-ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha",Route::Selected,true});
        m_modes.push_back({"A-ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha+VelocityInEdge",Route::SelectedVelocityInEdge,true});
        m_modes.push_back({"A-T2X-R+Tier05",Route::NativeT2XR,true,true,Tiers::Tier05});
        m_modes.push_back({"A-ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha+Tier05",Route::Selected,true,true,Tiers::Tier05});
        m_modes.push_back({"A-ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha+VelocityInEdge+Tier05",Route::SelectedVelocityInEdge,true,true,Tiers::Tier05});
        m_modes.push_back({"A-T2X-R+Tier1p",Route::NativeT2XR,true,true,Tiers::Tier1p});
        m_modes.push_back({"A-ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha+Tier1p",Route::Selected,true,true,Tiers::Tier1p});
        m_modes.push_back({"A-ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha+VelocityInEdge+Tier1p",Route::SelectedVelocityInEdge,true,true,Tiers::Tier1p});
        m_modes.push_back({"A-T2X-R+Tier1pRGBA8",Route::NativeT2XR,true,true,Tiers::Tier1pRGBA8});
        m_modes.push_back({"A-ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha+Tier1pRGBA8",Route::Selected,true,true,Tiers::Tier1pRGBA8});
        m_modes.push_back({"A-ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha+VelocityInEdge+Tier1pRGBA8",Route::SelectedVelocityInEdge,true,true,Tiers::Tier1pRGBA8});
        // Reprojection Off: same-pixel history and previous edges, no camera velocity pass.
        m_modes.push_back({"O-T2X",Route::NativeT2XR,false,false});
        m_modes.push_back({"ABL-ET2X-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha",Route::Selected,false,false});
        m_modes.push_back({"A-T2X",Route::NativeT2XR,true,false});
        m_modes.push_back({"A-ABL-ET2X-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha",Route::Selected,true,false});
        m_modes.push_back({"A-T2X+Tier05",Route::NativeT2XR,true,false,Tiers::Tier05});
        m_modes.push_back({"A-ABL-ET2X-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha+Tier05",Route::Selected,true,false,Tiers::Tier05});
        m_modes.push_back({"A-T2X+Tier1p",Route::NativeT2XR,true,false,Tiers::Tier1p});
        m_modes.push_back({"A-ABL-ET2X-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha+Tier1p",Route::Selected,true,false,Tiers::Tier1p});
        m_modes.push_back({"A-T2X+Tier1pRGBA8",Route::NativeT2XR,true,false,Tiers::Tier1pRGBA8});
        m_modes.push_back({"A-ABL-ET2X-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha+Tier1pRGBA8",Route::Selected,true,false,Tiers::Tier1pRGBA8});
    }
    void Tick(AutoBenchTool& tool,float) override {
        const double now=m_parent.GetApplication().GetTimeFromStart();
        if(!m_started) {
            m_started=true;m_parent.GetSMAA()->GetSettings().Preset=vaSMAAWrapper::PRESET_ULTRA;
            m_parent.Settings().SceneChoice=m_minecraft?CMAA2Sample::SceneSelectionType::MinecraftLostEmpire:CMAA2Sample::SceneSelectionType::LumberyardBistro;
            m_parent.SetRequireDeterminism(true);m_parent.SetFixedDeltaTime(1.0f/60.0f);
            m_parent.PostProcessTonemap()->Settings().AutoExposureAdaptationSpeed=std::numeric_limits<float>::infinity();
            vaUIManager::GetInstance().SetVisible(false);vaUIManager::GetInstance().SetConsoleVisible(false);
            auto& app=const_cast<vaApplicationBase&>(m_parent.GetApplication());app.SetVsync(false);app.SetFramerateLimit(0);
            tool.ReportStart();
            tool.ReportAddRowValues({"presentation_timeline","240","60","120","60","60fps","2.0"});
            tool.ReportAddText("Selected-temporal harness: native T2X, selected route and case19 with reprojection, native T2X and selected route without it; each Original and Adaptive.\r\n");
            tool.ReportAddText(std::string("Scene: ")+(m_minecraft?"minecraft":"bistro")+"\r\nUltra; fixed60; still60/move120/still60 from play time 2.0; native paired pattern On; case17 pattern Off; -R modes camera/depth reprojection only, other modes same-pixel history.\r\n");
            tool.ReportAddText("Adaptive tiers: shipped (finalDelta 0.1 / 0.333: 4/3, 8/8, 32/16); data-derived Ultra 19.5/255, 51.5/255: +Tier05 5/16, 12/16, 24/16; +Tier1p 3/16, 8/16, 20/16; +Tier1pRGBA8 the same with the tier in an RGBA8 edge target. No per-frame tier-target clear.\r\n");
            static const char *phases[]={"Capture: RGB PNG every frame; production shaders only; no diagnostics.\r\n",
                "Smoke: PNG/query/readback Off; 30s precondition; 300 warmup; 240 frames x 1.\r\n",
                "Benchmark: PNG/query/readback Off; 30s precondition; 300 warmup; 4800 frames x 6 alternating repeats. History reset at each 240-frame loop.\r\n",
                "ReferenceCapture: SuperSampleReference PNG every frame, 60 warmup; no temporal history.\r\n"};
            tool.ReportAddText(phases[int(m_phase)]);
            if(Reference())tool.ReportAddText(vaStringTools::Format("SS-Reference: %dx linear resolution, %dx%d within-frame grid, %dx MSAA. Spatial reference proxy, not temporal ground truth.\r\n",
                m_parent.GetSSResScale(),m_parent.GetSSGridRes(),m_parent.GetSSGridRes(),m_parent.GetSSMSAASampleCount()));
            tool.ReportAddText("timing columns: type,mode,run,metric,samples,mean_ms,median_ms,p95_ms,p99_ms,stddev_ms,slowest_one_percent_equivalent_fps\r\n");
            tool.ReportAddText("metric@still: timeline phases 0-60 and 181-239; metric@moving: phases 61-180 (camera differs from the previous frame).\r\n");
            std::wstring report=tool.ReportGetDir();while(!report.empty()&&(report.back()==L'\\'||report.back()==L'/'))report.pop_back();
            static const wchar_t *dirs[]={L"/capture/",L"/smoke/",L"/timing/",L"/reference/"};
            m_output+=std::wstring(dirs[int(m_phase)])+std::wstring(m_minecraft?L"minecraft/":L"bistro/")+report.substr(report.find_last_of(L"\\/")+1)+L"/";
            tool.ReportAddRowValues({"capture_root",vaStringTools::SimpleNarrow(m_output)});
            Configure();if(!Capturing())m_until=now+30;
        }else {
            if(m_until!=0) {
                if(now<m_until){m_parent.GetFlythroughCameraController()->SetPlayTime(2);return;}
                m_until=0;Configure();
            }else {
                if(!m_rendered){if(now-m_lastProgress>90){m_failed=true;tool.ReportAddText("Render-readiness timeout.\r\n");Finish(tool);}return;}
                m_rendered=false;m_lastProgress=now;
                if(!Capturing()&&m_frame>=0) {
                    for(const auto name:{"WholeFrame","SMAA","SR_CameraVelocity","SF_Spatial","SR_Resolve"}) {
                        // Case 19 and the reprojection-Off modes issue no GPU work in the velocity scope.
                        const bool noVelocity=Current().route==Route::SelectedVelocityInEdge||!Current().reprojection;
                        const bool mayBeZero=noVelocity&&!strcmp(name,"SR_CameraVelocity");
                        const double t=Time(name);if(!std::isfinite(t)||t<0||(t==0&&!mayBeZero))m_failed=true;
                        m_samples[name].push_back(t);
                        // Split by timeline phase: the camera moves on phases 61-180 (120 frames) and is
                        // still on phases 0-60 and 181-239 (120 frames).
                        if(strcmp(name,"SR_CameraVelocity")){const int p=m_frame%240;m_samples[std::string(name)+(p>=61&&p<=180?"@moving":"@still")].push_back(t);}
                    }
                    m_samples["WallFrame"].push_back((now-m_lastTick)*1000.0);
                }
                ++m_frame;
                if(m_frame>=(Capturing()?240:m_measureFrames)) {
                    if(!Capturing())for(auto& kv:m_samples)Summarize(tool,kv.first,kv.second);
                    if(++m_slot==int(m_modes.size())){m_slot=0;++m_run;}
                    if(m_run==(Capturing()?1:m_repeats)){Finish(tool);return;}Configure();
                }
            }
        }
        const auto c=Current();auto s=m_parent.GetSMAA();
        m_lastTick=now;const int phase=m_frame<0?0:m_frame%240;
        if(m_frame>=0&&phase==0)s->ResetTemporalHistory();
        m_parent.GetFlythroughCameraController()->SetPlayTime(2.0f+float(vaMath::Clamp(phase-60,0,120))/60.0f);
    }
    void OnRender(AutoBenchTool&) override {}
    void OnRenderComparePoint(AutoBenchTool& tool,vaImageCompareTool&,vaRenderDeviceContext& ctx,const shared_ptr<vaTexture>& color,shared_ptr<vaPostProcess>&) override {
        if(m_done)return;m_rendered=true;const auto s=m_parent.GetSMAA();const auto c=Current();
        const auto jitter=s->GetLastTemporalProjectionOffset();bool ok;
        if(Reference())ok=m_parent.Settings().CurrentAAOption==CMAA2Sample::AAType::SuperSampleReference;
        else {
            ok=m_parent.Settings().CurrentAAOption==(c.reprojection?CMAA2Sample::AAType::SMAA_T2x_Reprojected:CMAA2Sample::AAType::SMAA_T2x)&&s->GetTemporalModeEnabled()&&s->GetTemporalReprojectionEnabled()==c.reprojection;
            ok=ok&&s->IsTemporalRoute(c.route,c.adaptive,c.reprojection);
            ok=ok&&s->IsAdaptiveResearchApplied()&&s->GetAdaptiveResearch()==ResearchFor(c);
            // Edge target actually in use: R8G8B8A8 (28) with the tier in it, else R8G8 (49).
            ok=ok&&s->GetEdgeFormatInUse()==(c.tiers==Tiers::Tier1pRGBA8?28:49);
            ok=ok&&((s->GetPresentedOutputOverride()!=nullptr)==(c.route!=Route::NativeT2XR));
            ok=ok&&(c.route!=Route::NativeT2XR?(jitter.x==0&&jitter.y==0):(abs(jitter.x)==.25f&&abs(jitter.y)==.25f));
        }
        // Fixed output size: a window/display change during a run invalidates captures and timing.
        if(color->GetSizeX()!=1920||color->GetSizeY()!=1061){ok=false;tool.ReportAddRowValues({"failed_size",c.name,std::to_string(m_frame),std::to_string(color->GetSizeX()),std::to_string(color->GetSizeY()),"FAIL"});}
        if(!ok)tool.ReportAddRowValues({"failed_state",c.name,std::to_string(m_frame),"FAIL"});
        m_failed=m_failed||!ok;if(!Capturing()||m_frame<0)return;
        tool.ReportAddRowValues({"mode_check",c.name,std::to_string(m_frame),vaStringTools::Format("%.6f",jitter.x),vaStringTools::Format("%.6f",jitter.y),ok?"PASS":"FAIL"});
        const auto dir=m_output+vaStringTools::SimpleWiden(c.name)+L"/";vaFileTools::EnsureDirectoryExists(dir);
        if(!color->SaveToPNGFile(ctx,dir+vaStringTools::SimpleWiden(vaStringTools::Format("frame_%05d.png",m_frame))))m_failed=true;
    }
    bool IsDone(AutoBenchTool&) const override {return m_done;}
    float GetProgress() const override {return float(m_slot)/float(m_modes.size());}
};

static void QueueColorBlendOptimization(CMAA2Sample& parent,AutoBenchTool& tool) {
    using Phase=BenchItemColorBlendOptimization::Phase;
    static const std::pair<const wchar_t*,Phase> commands[]={
        {L"smaaColorBlendOptimizationCapture",Phase::Capture},{L"smaaColorBlendOptimizationReferenceCapture",Phase::Reference},
        {L"smaaColorBlendOptimizationSmoke",Phase::Smoke},{L"smaaColorBlendOptimizationBenchmark",Phase::Benchmark}};
    for(const auto& p:parent.GetApplication().GetCommandLineParameters()) {
        for(const auto& command:commands) {
            if(_wcsicmp(p.first.c_str(),command.first)!=0)continue;
            std::wistringstream input(p.second);std::wstring scene,output;input>>scene>>output;
            if((scene!=L"bistro"&&scene!=L"minecraft")||output.empty()){VA_LOG_ERROR("Expected scene and output path without spaces");return;}
            tool.AddTask(std::make_shared<BenchItemColorBlendOptimization>(parent,command.second,scene==L"minecraft",output));return;
        }
    }
}
