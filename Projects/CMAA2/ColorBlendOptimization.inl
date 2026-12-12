#include <map>
#include <cmath>

// Paired harness (same process, same timeline), still-phase replacement (experiment/still-t2x-replace):
// native case 4, Adaptive (Ultra) + selected route + (c') Cross5, the still-phase T2x stage with the
// immediate decision after 2 still frames (Now2: paired jitter and a full-screen two-frame blend before
// the edge resolve), and Swap: the same jitter, but still frames skip the camera velocity pass and stage
// frames write the two-frame blend from the neighborhood pass instead of the blend pass and the resolve.
// experiment/still-t2x-replace-phase-color adds SwapPhase and SwapPhaseWarm: Swap with the same-phase colour
// check (a pixel blends only where frames t and t-2, and t-1 and t-3, match). Strict does not blend on the
// first three replaced frames of a run, Warm blends there without the check, Guard (SwapPhaseGuard) blends
// there where the previous colour lies in the current input 3x3 range.
//   Capture:   RGB PNG for every frame of every mode (no diagnostics). On the procedural stress
//              scene (thin-lines/object-motion/combined, from 487f5c9) a supersample reference is captured too.
//   Smoke/Benchmark: GPU timing of the temporal modes, PNG/query/readback/pass timers Off.
class BenchItemColorBlendOptimization : public AutoBenchToolWorkItem {
public:
    enum class Phase {Capture, Smoke, Benchmark};
    using Stress=CMAA2Sample::SMAATemporalStressScenario;
private:
    using Route=vaSMAAWrapper::TemporalRoute;
    using Filter=vaSMAAWrapper::SelectedHistoryFilter;
    struct Mode {const char *name; Route route; Filter filter=Filter::None; bool spatial=false; bool adaptive=false; int stillFrames=0; bool reference=false; bool motionGuard=false; bool clamp=false; bool immediate=false; bool replace=false; int phase=0;};
    std::vector<Mode> m_modes;
    Phase m_phase;
    Stress m_stress;
    std::string m_sceneName;
    bool StressScene() const {return m_stress!=Stress::MaxValue;}
    bool m_minecraft,m_started=false,m_done=false,m_failed=false,m_rendered=false;
    int m_slot=0,m_frame=-60,m_run=0,m_measureFrames,m_repeats;
    double m_until=0,m_lastProgress=0,m_lastTick=0;
    std::wstring m_output;
    std::map<std::string,std::vector<double>> m_samples;
    bool Capturing() const {return m_phase==Phase::Capture;}
    Mode Current() const {return m_modes[m_run%2?m_modes.size()-1-m_slot:m_slot];}
    void Configure() {
        const auto c=Current();auto s=m_parent.GetSMAA();
        s->CleanupTemporaryResources();
        m_parent.Settings().CurrentAAOption=c.reference?CMAA2Sample::AAType::SuperSampleReference:c.spatial?CMAA2Sample::AAType::SMAA:CMAA2Sample::AAType::SMAA_T2x_Reprojected;
        s->SetSelectedHistoryFilter(c.filter);s->SetAdaptiveSearch(c.adaptive);s->SetStillT2XStage(c.stillFrames);s->SetStillT2XMotionGuard(c.motionGuard);s->SetStillT2XNeighborhoodClamp(c.clamp);s->SetStillT2XImmediate(c.immediate);s->SetStillT2XReplace(c.replace);s->SetStillT2XPhaseColor(c.phase);
        if(!c.spatial&&!c.reference)s->ApplyTemporalRoute(c.route);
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
    // Moving frames are phases 61..180 of each 240-frame loop (the camera changed since the last frame).
    static bool MovingPhase(int phase) {return phase>=61&&phase<=180;}
    void Summarize(AutoBenchTool& tool,const std::string& metric,std::vector<double> v) {
        const bool split=metric.find('/')!=std::string::npos;
        if(v.empty()||v.size()!=size_t(split?m_measureFrames/2:m_measureFrames)){m_failed=true;return;}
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
    BenchItemColorBlendOptimization(CMAA2Sample& parent,Phase phase,bool minecraft,std::wstring output,Stress stress=Stress::MaxValue):
        AutoBenchToolWorkItem(parent),m_phase(phase),m_stress(stress),m_minecraft(minecraft),
        m_measureFrames(phase==Phase::Smoke?240:4800),m_repeats(phase==Phase::Smoke?1:6),m_output(output) {
        static const char *sel="ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha";
        static const std::string names[]={sel,std::string(sel)+"+HistoryVelocityPingPongCross5",
            std::string("A-")+sel,std::string("A-")+sel+"+HistoryVelocityPingPongCross5",
            std::string("A-")+sel+"+HistoryVelocityPingPongCross5+StillT2XStage1",std::string("A-")+sel+"+HistoryVelocityPingPongCross5+StillT2XStage4",
            std::string("A-")+sel+"+HistoryVelocityPingPongCross5+StillT2X1Guard",
            std::string("A-")+sel+"+HistoryVelocityPingPongCross5+StillT2X1GuardClamp",
            std::string("A-")+sel+"+HistoryVelocityPingPongCross5+StillT2X1Now",
            std::string("A-")+sel+"+HistoryVelocityPingPongCross5+StillT2X2Now",
            std::string("A-")+sel+"+HistoryVelocityPingPongCross5+StillT2X2Swap",
            std::string("A-")+sel+"+HistoryVelocityPingPongCross5+StillT2X2SwapPhase",
            std::string("A-")+sel+"+HistoryVelocityPingPongCross5+StillT2X2SwapPhaseWarm",
            std::string("A-")+sel+"+HistoryVelocityPingPongCross5+StillT2X2SwapPhaseGuard"};
        // SMAA 1X and the Original selected-route modes are in the c28 capture of the base branch; this
        // branch captures and times native case 4 and the final combination (both bridge to c28) and the
        // still-stage variants (wait 1 or 4 still frames; wait 1 with the motion guard, and also with the
        // 3x3 clamp of the previous colour). The last two names are short so that capture paths stay
        // within MAX_PATH (StillT2X1Guard = StillT2XStage1 + motion guard, Clamp = 3x3 clamp). Now: the
        // immediate decision after 1 or 2 still frames (the jitter follows the frame's own camera).
        // This branch keeps case 4, the final combination and Now2 (all three bridge to the earlier
        // captures) and adds Swap (Now2's jitter and stage frames with the replacement).
        m_modes.push_back({"O-T2X-R",Route::NativeT2XR});
        m_modes.push_back({names[3].c_str(),Route::Selected,Filter::VelocityPingPongCross5,false,true});
        m_modes.push_back({names[9].c_str(),Route::Selected,Filter::VelocityPingPongCross5,false,true,2,false,false,false,true});
        m_modes.push_back({names[10].c_str(),Route::Selected,Filter::VelocityPingPongCross5,false,true,2,false,false,false,true,true});
        m_modes.push_back({names[11].c_str(),Route::Selected,Filter::VelocityPingPongCross5,false,true,2,false,false,false,true,true,1});
        m_modes.push_back({names[12].c_str(),Route::Selected,Filter::VelocityPingPongCross5,false,true,2,false,false,false,true,true,2});
        m_modes.push_back({names[13].c_str(),Route::Selected,Filter::VelocityPingPongCross5,false,true,2,false,false,false,true,true,3});
        m_sceneName=StressScene()?CMAA2Sample::GetSMAATemporalStressScenarioName(stress):(minecraft?"minecraft":"bistro");
        // 2x resolution, 3x3 grid, 8x MSAA, no history: a spatial reference proxy, not temporal ground truth.
        if(StressScene())m_modes.push_back({"SS-Reference",Route::NativeT2XR,Filter::None,false,false,0,true});
    }
    void Tick(AutoBenchTool& tool,float) override {
        const double now=m_parent.GetApplication().GetTimeFromStart();
        if(!m_started) {
            m_started=true;m_parent.GetSMAA()->GetSettings().Preset=vaSMAAWrapper::PRESET_ULTRA;
            m_parent.Settings().SceneChoice=StressScene()?CMAA2Sample::SceneSelectionType::SMAATemporalStressTest:
                m_minecraft?CMAA2Sample::SceneSelectionType::MinecraftLostEmpire:CMAA2Sample::SceneSelectionType::LumberyardBistro;
            m_parent.SetRequireDeterminism(true);m_parent.SetFixedDeltaTime(1.0f/60.0f);
            m_parent.PostProcessTonemap()->Settings().AutoExposureAdaptationSpeed=std::numeric_limits<float>::infinity();
            vaUIManager::GetInstance().SetVisible(false);vaUIManager::GetInstance().SetConsoleVisible(false);
            auto& app=const_cast<vaApplicationBase&>(m_parent.GetApplication());app.SetVsync(false);app.SetFramerateLimit(0);
            tool.ReportStart();
            tool.ReportAddRowValues({"presentation_timeline","240","60","120","60","60fps","2.0"});
            tool.ReportAddText("Still-phase replacement harness: native case4, Adaptive (Ultra 1% tiers, RGBA8 edge target) + selected route + (c') Cross5, the still-phase T2x stage with the immediate decision after 2 still frames (Now2), Swap (Now2 jitter; still frames skip the velocity pass, stage frames blend in the neighborhood pass and skip the blend pass and the selected resolve), and SwapPhase/SwapPhaseWarm (Swap with the same-phase colour check, t vs t-2 and t-1 vs t-3, tolerance 1.5/255 sRGB; Strict does not blend on the first three replaced frames, Warm blends there unchecked, Guard blends there where the previous colour lies in the current input 3x3 range plus 2/255).\r\n");
            if(StressScene())tool.ReportAddText("Scene: SMAA Temporal Stress Test, scenario "+m_sceneName+"\r\nUltra; fixed60; procedural state at time frame/60 s (ca89855 timeline); camera fixed unless the scenario moves it; native paired pattern On; camera/depth reprojection only, object motion vectors not connected. SS-Reference: 2x resolution, 3x3 grid, 8x MSAA, no history.\r\n");
            else tool.ReportAddText(std::string("Scene: ")+(m_minecraft?"minecraft":"bistro")+"\r\nUltra; fixed60; still60/move120/still60 from play time 2.0; native paired pattern On; case17 pattern Off; camera/depth reprojection only.\r\n");
            static const char *phases[]={"Capture: RGB PNG every frame; production shaders only; no diagnostics.\r\n",
                "Smoke: PNG/query/readback Off; 30s precondition; 300 warmup; 240 frames x 1.\r\n",
                "Benchmark: PNG/query/readback Off; 30s precondition; 300 warmup; 4800 frames x 6 alternating repeats. History reset at each 240-frame loop.\r\n"};
            tool.ReportAddText(phases[int(m_phase)]);
            tool.ReportAddText("timing columns: type,mode,run,metric,samples,mean_ms,median_ms,p95_ms,p99_ms,stddev_ms,slowest_one_percent_equivalent_fps\r\n");
            std::wstring report=tool.ReportGetDir();while(!report.empty()&&(report.back()==L'\\'||report.back()==L'/'))report.pop_back();
            static const wchar_t *dirs[]={L"/capture/",L"/smoke/",L"/timing/"};
            m_output+=std::wstring(dirs[int(m_phase)])+vaStringTools::SimpleWiden(m_sceneName)+L"/"+report.substr(report.find_last_of(L"\\/")+1)+L"/";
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
                    const std::string half=MovingPhase(m_frame%240)?"/moving":"/still";
                    for(const auto name:{"WholeFrame","SMAA","SR_CameraVelocity","SF_Spatial","SR_Resolve","SR_StillT2XStage"}) {
                        // Case 19 issues no GPU work in the velocity scope, and only still-stage frames in the
                        // still-phase T2x scope; their readings may be zero. Swap skips the velocity pass on
                        // still frames and the resolve on stage frames.
                        const bool mayBeZero=(Current().route==Route::SelectedVelocityInEdge&&!strcmp(name,"SR_CameraVelocity"))||!strcmp(name,"SR_StillT2XStage")
                            ||(Current().replace&&(!strcmp(name,"SR_CameraVelocity")||!strcmp(name,"SR_Resolve")));
                        const double t=Time(name);if(!std::isfinite(t)||t<0||(t==0&&!mayBeZero))m_failed=true;
                        m_samples[name].push_back(t);m_samples[name+half].push_back(t);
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
        // Stress scene: the scene state (and its fixed or panning camera) follows time frame/60 s, warm-up included.
        if(StressScene())m_parent.SetSMAATemporalStressTestState(m_stress,float(m_frame)/60.0f);
        else m_parent.GetFlythroughCameraController()->SetPlayTime(2.0f+float(vaMath::Clamp(phase-60,0,120))/60.0f);
    }
    void OnRender(AutoBenchTool&) override {}
    void OnRenderComparePoint(AutoBenchTool& tool,vaImageCompareTool&,vaRenderDeviceContext& ctx,const shared_ptr<vaTexture>& color,shared_ptr<vaPostProcess>&) override {
        if(m_done)return;m_rendered=true;const auto s=m_parent.GetSMAA();const auto c=Current();
        bool ok=s->GetSelectedHistoryFilter()==c.filter&&s->GetAdaptiveSearch()==c.adaptive&&s->GetStillT2XStage()==c.stillFrames&&s->GetStillT2XMotionGuard()==c.motionGuard&&s->GetStillT2XNeighborhoodClamp()==c.clamp&&s->GetStillT2XImmediate()==c.immediate&&s->GetStillT2XReplace()==c.replace&&s->GetStillT2XPhaseColor()==c.phase;
        const bool stage=s->LastFrameUsedStillT2XStage();
        const auto jitter=s->GetLastTemporalProjectionOffset();
        if(c.reference)ok=m_parent.Settings().CurrentAAOption==CMAA2Sample::AAType::SuperSampleReference;
        else if(c.spatial)ok=ok&&m_parent.Settings().CurrentAAOption==CMAA2Sample::AAType::SMAA&&!s->GetTemporalModeEnabled()&&!s->GetTemporalReprojectionEnabled()&&s->GetPresentedOutputOverride()==nullptr;
        else {
            ok=ok&&m_parent.Settings().CurrentAAOption==CMAA2Sample::AAType::SMAA_T2x_Reprojected&&s->GetTemporalModeEnabled()&&s->GetTemporalReprojectionEnabled();
            ok=ok&&s->IsTemporalRoute(c.route);
            ok=ok&&((s->GetPresentedOutputOverride()!=nullptr)==(c.route!=Route::NativeT2XR));
            ok=ok&&(!stage||c.stillFrames>0)&&(!s->LastFrameSkippedStillT2XBlend()||(stage&&c.motionGuard));
            ok=ok&&!(c.immediate&&s->LastFrameStillDecisionMismatch());
            // Swap: every stage frame uses the fused blend, and the velocity pass is skipped exactly on the
            // frames whose camera equals the previous frame's (phases 1..60 and 181..239 after the reset).
            ok=ok&&s->LastFrameStillReplaced()==(c.replace&&stage);
            ok=ok&&(!s->LastFrameVelocitySkipped()||c.replace);
            // Same-phase check: a variant exactly on the replaced frames of the phase modes.
            ok=ok&&((s->LastFrameStillPhaseVariant()!=0)==(c.phase!=0&&s->LastFrameStillReplaced()));
            // (On the stress scene only object-motion keeps the camera fixed for all 240 frames.)
            if(m_frame>=0&&(!StressScene()||m_stress==Stress::ObjectMotionDisocclusion)){const int ph=m_frame%240;
                const bool same=ph!=0&&(StressScene()||!MovingPhase(ph));ok=ok&&s->LastFrameVelocitySkipped()==(c.replace&&same);}
            const bool jittered=c.route==Route::NativeT2XR||stage;
            ok=ok&&(jittered?(abs(jitter.x)==.25f&&abs(jitter.y)==.25f):(jitter.x==0&&jitter.y==0));
        }
        // Fixed output size: a window/display change during a run invalidates captures and timing.
        if(color->GetSizeX()!=1920||color->GetSizeY()!=1061){ok=false;tool.ReportAddRowValues({"failed_size",c.name,std::to_string(m_frame),std::to_string(color->GetSizeX()),std::to_string(color->GetSizeY()),"FAIL"});}
        if(!ok)tool.ReportAddRowValues({"failed_state",c.name,std::to_string(m_frame),"FAIL"});
        m_failed=m_failed||!ok;if(!Capturing()||m_frame<0)return;
        tool.ReportAddRowValues({"mode_check",c.name,std::to_string(m_frame),vaStringTools::Format("%.6f",jitter.x),vaStringTools::Format("%.6f",jitter.y),c.reference?"reference":stage?(s->LastFrameSkippedStillT2XBlend()?"still_t2x_stage_guarded":s->LastFrameStillReplaced()?"still_t2x_stage_replaced":"still_t2x_stage"):"no_stage",
            s->LastFrameVelocitySkipped()?"velocity_skipped":"velocity_computed",ok?"PASS":"FAIL"});
        if(c.phase)tool.ReportAddRowValues({"phase_check",c.name,std::to_string(m_frame),std::to_string(s->LastFrameStillPhaseVariant())});
        const auto dir=m_output+vaStringTools::SimpleWiden(c.name)+L"/";vaFileTools::EnsureDirectoryExists(dir);
        if(!color->SaveToPNGFile(ctx,dir+vaStringTools::SimpleWiden(vaStringTools::Format("frame_%05d.png",m_frame)))){m_failed=true;tool.ReportAddRowValues({"failed_png",c.name,std::to_string(m_frame),"FAIL"});}
    }
    bool IsDone(AutoBenchTool&) const override {return m_done;}
    float GetProgress() const override {return float(m_slot)/float(m_modes.size());}
};

static void QueueColorBlendOptimization(CMAA2Sample& parent,AutoBenchTool& tool) {
    using Phase=BenchItemColorBlendOptimization::Phase;
    static const std::pair<const wchar_t*,Phase> commands[]={
        {L"smaaColorBlendOptimizationCapture",Phase::Capture},
        {L"smaaColorBlendOptimizationSmoke",Phase::Smoke},{L"smaaColorBlendOptimizationBenchmark",Phase::Benchmark}};
    for(const auto& p:parent.GetApplication().GetCommandLineParameters()) {
        for(const auto& command:commands) {
            if(_wcsicmp(p.first.c_str(),command.first)!=0)continue;
            std::wistringstream input(p.second);std::wstring scene,output;input>>scene>>output;
            using Stress=BenchItemColorBlendOptimization::Stress;
            const Stress stress=scene==L"thin-lines"?Stress::ThinLinesCameraPan:scene==L"object-motion"?Stress::ObjectMotionDisocclusion:
                scene==L"combined"?Stress::CombinedCameraAndObjectMotion:Stress::MaxValue;
            if((scene!=L"bistro"&&scene!=L"minecraft"&&stress==Stress::MaxValue)||output.empty()){VA_LOG_ERROR("Expected scene (bistro, minecraft, thin-lines, object-motion, combined) and output path without spaces");return;}
            if(stress!=Stress::MaxValue&&command.second!=Phase::Capture){VA_LOG_ERROR("The stress scene is capture-only");return;}
            tool.AddTask(std::make_shared<BenchItemColorBlendOptimization>(parent,command.second,scene==L"minecraft",output,stress));return;
        }
    }
}
