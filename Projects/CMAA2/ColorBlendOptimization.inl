#include <map>
#include <cmath>

// Paired harness (same process, same timeline), Adaptive + selected route + (c') Cross5: SMAA 1X
// (Original and Adaptive, Ultra), native case 4, and the selected route alone and with (c') Cross5,
// each with Original and Adaptive SMAA.
//   Capture:   RGB PNG for every frame of every mode (no diagnostics).
//   Smoke/Benchmark: GPU timing of the temporal modes, PNG/query/readback/pass timers Off.
//   Coverage: the selected-route modes only, no PNG; counts the pixels the selected resolve runs on
//     (occlusion query, CPU wait), like Capture 60 warmup + 240 frames. Not a timing run.
class BenchItemColorBlendOptimization : public AutoBenchToolWorkItem {
public:
    enum class Phase {Capture, Smoke, Benchmark, Coverage};
private:
    using Route=vaSMAAWrapper::TemporalRoute;
    using Filter=vaSMAAWrapper::SelectedHistoryFilter;
    struct Mode {const char *name; Route route; Filter filter=Filter::None; bool spatial=false; bool adaptive=false;};
    std::vector<Mode> m_modes;
    Phase m_phase;
    bool m_minecraft,m_started=false,m_done=false,m_failed=false,m_rendered=false;
    int m_slot=0,m_frame=-60,m_run=0,m_measureFrames,m_repeats;
    double m_until=0,m_lastProgress=0,m_lastTick=0;
    std::wstring m_output;
    std::map<std::string,std::vector<double>> m_samples;
    // Capture and Coverage run the 240-frame timeline once; only Capture writes PNG.
    bool Capturing() const {return m_phase==Phase::Capture||m_phase==Phase::Coverage;}
    Mode Current() const {return m_modes[m_run%2?m_modes.size()-1-m_slot:m_slot];}
    void Configure() {
        const auto c=Current();auto s=m_parent.GetSMAA();
        s->CleanupTemporaryResources();
        m_parent.Settings().CurrentAAOption=c.spatial?CMAA2Sample::AAType::SMAA:CMAA2Sample::AAType::SMAA_T2x_Reprojected;
        s->SetSelectedHistoryFilter(c.filter);s->SetAdaptiveSearch(c.adaptive);s->SetSelectedCoverageQuery(m_phase==Phase::Coverage);
        if(!c.spatial)s->ApplyTemporalRoute(c.route);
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
        if(v.size()!=size_t(m_measureFrames)){m_failed=true;return;}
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
        static const char *sel="ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha";
        static const std::string names[]={sel,std::string(sel)+"+HistoryVelocityPingPongCross5",
            std::string("A-")+sel,std::string("A-")+sel+"+HistoryVelocityPingPongCross5"};
        if(m_phase==Phase::Capture) {
            m_modes.push_back({"O-1X",Route::NativeT2XR,Filter::None,true});
            m_modes.push_back({"A-1X",Route::NativeT2XR,Filter::None,true,true});
        }
        if(m_phase!=Phase::Coverage)m_modes.push_back({"O-T2X-R",Route::NativeT2XR});
        m_modes.push_back({names[0].c_str(),Route::Selected});
        m_modes.push_back({names[1].c_str(),Route::Selected,Filter::VelocityPingPongCross5});
        m_modes.push_back({names[2].c_str(),Route::Selected,Filter::None,false,true});
        m_modes.push_back({names[3].c_str(),Route::Selected,Filter::VelocityPingPongCross5,false,true});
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
            tool.ReportAddText("Adaptive + Cross5 harness: SMAA 1X Original/Adaptive (capture only), native case4, selected route and selected route + (c') Cross5, each Original and Adaptive (Ultra 1% tiers, RGBA8 edge target).\r\n");
            tool.ReportAddText(std::string("Scene: ")+(m_minecraft?"minecraft":"bistro")+"\r\nUltra; fixed60; still60/move120/still60 from play time 2.0; native paired pattern On; case17 pattern Off; camera/depth reprojection only.\r\n");
            static const char *phases[]={"Capture: RGB PNG every frame; production shaders only; no diagnostics.\r\n",
                "Smoke: PNG/query/readback Off; 30s precondition; 300 warmup; 240 frames x 1.\r\n",
                "Benchmark: PNG/query/readback Off; 30s precondition; 300 warmup; 4800 frames x 6 alternating repeats. History reset at each 240-frame loop.\r\n",
                "Coverage: selected-route modes; no PNG; occlusion + pipeline-statistics query around the selected resolve, CPU wait; 60 warmup; 240 frames. Not a timing run.\r\ncoverage columns: type,mode,frame,selected_pixels,selected_percent,ps_invocations\r\n"};
            tool.ReportAddText(phases[int(m_phase)]);
            tool.ReportAddText("timing columns: type,mode,run,metric,samples,mean_ms,median_ms,p95_ms,p99_ms,stddev_ms,slowest_one_percent_equivalent_fps\r\n");
            std::wstring report=tool.ReportGetDir();while(!report.empty()&&(report.back()==L'\\'||report.back()==L'/'))report.pop_back();
            static const wchar_t *dirs[]={L"/capture/",L"/smoke/",L"/timing/",L"/coverage/"};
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
                        // Case 19 issues no GPU work in the velocity scope; its reading may be zero.
                        const bool mayBeZero=Current().route==Route::SelectedVelocityInEdge&&!strcmp(name,"SR_CameraVelocity");
                        const double t=Time(name);if(!std::isfinite(t)||t<0||(t==0&&!mayBeZero))m_failed=true;
                        m_samples[name].push_back(t);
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
        bool ok=s->GetSelectedHistoryFilter()==c.filter&&s->GetAdaptiveSearch()==c.adaptive;
        const auto jitter=s->GetLastTemporalProjectionOffset();
        if(c.spatial)ok=ok&&m_parent.Settings().CurrentAAOption==CMAA2Sample::AAType::SMAA&&!s->GetTemporalModeEnabled()&&!s->GetTemporalReprojectionEnabled()&&s->GetPresentedOutputOverride()==nullptr;
        else {
            ok=ok&&m_parent.Settings().CurrentAAOption==CMAA2Sample::AAType::SMAA_T2x_Reprojected&&s->GetTemporalModeEnabled()&&s->GetTemporalReprojectionEnabled();
            ok=ok&&s->IsTemporalRoute(c.route);
            ok=ok&&((s->GetPresentedOutputOverride()!=nullptr)==(c.route!=Route::NativeT2XR));
            ok=ok&&(c.route!=Route::NativeT2XR?(jitter.x==0&&jitter.y==0):(abs(jitter.x)==.25f&&abs(jitter.y)==.25f));
        }
        // Fixed output size: a window/display change during a run invalidates captures and timing.
        if(color->GetSizeX()!=1920||color->GetSizeY()!=1061){ok=false;tool.ReportAddRowValues({"failed_size",c.name,std::to_string(m_frame),std::to_string(color->GetSizeX()),std::to_string(color->GetSizeY()),"FAIL"});}
        if(!ok)tool.ReportAddRowValues({"failed_state",c.name,std::to_string(m_frame),"FAIL"});
        m_failed=m_failed||!ok;if(!Capturing()||m_frame<0)return;
        tool.ReportAddRowValues({"mode_check",c.name,std::to_string(m_frame),vaStringTools::Format("%.6f",jitter.x),vaStringTools::Format("%.6f",jitter.y),ok?"PASS":"FAIL"});
        if(m_phase==Phase::Coverage) {
            const long long pixels=s->LastFrameSelectedPixels(),invocations=s->LastFrameSelectedPSInvocations();
            const double total=double(color->GetSizeX())*double(color->GetSizeY());
            if(pixels<0||invocations<0||pixels>total)m_failed=true;
            tool.ReportAddRowValues({"coverage",c.name,std::to_string(m_frame),std::to_string(pixels),
                vaStringTools::Format("%.6f",100.0*double(pixels)/total),std::to_string(invocations)});
            return;
        }
        const auto dir=m_output+vaStringTools::SimpleWiden(c.name)+L"/";vaFileTools::EnsureDirectoryExists(dir);
        if(!color->SaveToPNGFile(ctx,dir+vaStringTools::SimpleWiden(vaStringTools::Format("frame_%05d.png",m_frame))))m_failed=true;
    }
    bool IsDone(AutoBenchTool&) const override {return m_done;}
    float GetProgress() const override {return float(m_slot)/float(m_modes.size());}
};

static void QueueColorBlendOptimization(CMAA2Sample& parent,AutoBenchTool& tool) {
    using Phase=BenchItemColorBlendOptimization::Phase;
    static const std::pair<const wchar_t*,Phase> commands[]={
        {L"smaaColorBlendOptimizationCapture",Phase::Capture},{L"smaaColorBlendOptimizationCoverageCapture",Phase::Coverage},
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
