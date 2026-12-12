#include <map>
#include <cmath>

// Paired harness (same process, same timeline) of the minimal still-phase branch: native case 4, the final
// combination (Adaptive Ultra 1% tiers + selected route + (c') Cross5), and the same with the still-phase
// replacement (Swap: after two still frames the paired T2x jitter, and the neighborhood pass writes the
// two-frame blend; still frames skip the velocity pass) and with the same-phase colour check (Strict).
//   Capture:   RGB PNG for every frame of every mode (no diagnostics). On the procedural stress scene
//              (thin-lines/object-motion/combined) a supersample reference is captured too.
//   Smoke/Benchmark: GPU timing of the four modes, PNG/query/readback/pass timers Off; every metric is also
//              split into still and moving frames.
// bistro-object: the world box around the scooter at the still pose (found with ProbeCapture; material vespa) and its
// travel at the peak of the motion (phase 120, world metres).
// Probe of bistro at the still pose: vespa triangles in x -5.262..-3.974, y -0.370..1.033, z 0.237..1.498 (Z up,
// pavement at 0.232); the box adds 3-4 cm and starts at z 0.234. The travel slides the scooter 1.2 m to the left on
// screen (world -y), behind the bollard in front of it (about 134 px, at most 3.5 px per frame).
static const vaBoundingBox kBistroObjectBox(vaVector3(-5.30f,-0.41f,0.234f),vaVector3(1.36f,1.48f,1.30f));
static const vaVector3 kBistroObjectTravel(0,-1.2f,0);
static vaVector3 BistroObjectOffset(int phase) {
    const float t=float(vaMath::Clamp(phase-60,0,120))/120.0f;
    return kBistroObjectTravel*(0.5f-0.5f*vaMath::Cos(2.0f*VA_PIf*t));
}

class BenchItemColorBlendOptimization : public AutoBenchToolWorkItem {
public:
    enum class Phase {Capture, Smoke, Benchmark, ProbeCapture};
    using Stress=CMAA2Sample::SMAATemporalStressScenario;
private:
    using Route=vaSMAAWrapper::TemporalRoute;
    struct Mode {const char *name; Route route; bool adaptive=false; bool cross5=false; bool replace=false; bool phaseCheck=false; bool reference=false; int depth=0;};
    std::vector<Mode> m_modes;
    Phase m_phase;
    Stress m_stress;
    std::string m_sceneName;
    bool StressScene() const {return m_stress!=Stress::MaxValue;}
    // bistro-object: Bistro with the camera still at play time 2.0 for all 240 frames and the exterior triangles in
    // kBistroObjectBox moving as one object in phases 61..180.
    bool m_bistroObject,m_objectLogged=false;
    bool m_minecraft,m_started=false,m_done=false,m_failed=false,m_rendered=false;
    int m_slot=0,m_frame=-60,m_run=0,m_measureFrames,m_repeats,m_width=-1,m_height=-1,m_fullscreen=-1;
    double m_until=0,m_lastProgress=0,m_lastTick=0;
    std::wstring m_output;
    std::map<std::string,std::vector<double>> m_samples;
    bool Capturing() const {return m_phase==Phase::Capture||m_phase==Phase::ProbeCapture;}
    Mode Current() const {return m_modes[m_run%2?m_modes.size()-1-m_slot:m_slot];}
    void Configure() {
        const auto c=Current();auto s=m_parent.GetSMAA();
        s->CleanupTemporaryResources();
        m_parent.Settings().CurrentAAOption=c.reference?CMAA2Sample::AAType::SuperSampleReference:CMAA2Sample::AAType::SMAA_T2x_Reprojected;
        s->SetAdaptiveSearch(c.adaptive);s->SetSelectedCross5(c.cross5);s->SetStillReplace(c.replace,c.phaseCheck);s->SetStillDepthRescue(c.depth);
        if(!c.reference)s->ApplyTemporalRoute(c.route);
        s->ResetTemporalHistory();m_frame=Capturing()?-60:-300;
        m_samples.clear();m_rendered=false;m_lastProgress=m_lastTick=m_parent.GetApplication().GetTimeFromStart();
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
    BenchItemColorBlendOptimization(CMAA2Sample& parent,Phase phase,bool minecraft,std::wstring output,Stress stress=Stress::MaxValue,bool bistroObject=false):
        AutoBenchToolWorkItem(parent),m_phase(phase),m_stress(stress),m_bistroObject(bistroObject),m_minecraft(minecraft),
        m_measureFrames(phase==Phase::Smoke?240:4800),m_repeats(phase==Phase::Smoke?1:6),m_output(output) {
        // The names are those of experiment/still-t2x-replace-phase-color, so the captures compare by name.
        static const std::string fin="A-ABL-ET2X-R-PreviousRawEdge-CatmullRomRGB-Fixed080-EncodedGamma2Blend+OPT-NeighborhoodNoDepth+PresentHistory+NoVelocityAlpha+HistoryVelocityPingPongCross5";
        static const std::string swap=fin+"+StillT2X2Swap",strict=fin+"+StillT2X2SwapPhase";
        m_modes.push_back({"O-T2X-R",Route::NativeT2XR});
        m_sceneName=bistroObject?"bistro-object":StressScene()?CMAA2Sample::GetSMAATemporalStressScenarioName(stress):(minecraft?"minecraft":"bistro");
        if(phase==Phase::ProbeCapture)return;
        m_modes.push_back({fin.c_str(),Route::Selected,true,true});
        m_modes.push_back({swap.c_str(),Route::Selected,true,true,true});
        m_modes.push_back({strict.c_str(),Route::Selected,true,true,true,true});
        // Depth rescue (Strict + 3x3 depth range test): Early on the first two replaced frames, All on every replaced frame.
        static const std::string early=strict+"DepthEarly",all=strict+"DepthAll";
        m_modes.push_back({early.c_str(),Route::Selected,true,true,true,true,false,1});
        // DepthAll leaves a 1-px ghost at moving edges (not adopted): captured, not timed.
        if(phase==Phase::Capture)m_modes.push_back({all.c_str(),Route::Selected,true,true,true,true,false,2});
        // 2x resolution, 3x3 grid, 8x MSAA, no history: a spatial reference proxy, not temporal ground truth.
        if(StressScene()||m_bistroObject)m_modes.push_back({"SS-Reference",Route::NativeT2XR,false,false,false,false,true});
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
            tool.ReportAddText("Minimal still-phase harness: native case4, Adaptive (Ultra 1% tiers, RGBA8 edge target) + selected route + (c') Cross5, the same with Swap (after 2 still frames: paired jitter, the neighborhood pass writes the two-frame blend, no selected resolve; still frames skip the velocity pass) and with Strict (Swap with the same-phase colour check, t vs t-2 and t-1 vs t-3, tolerance 1.5/255 sRGB, no blend on the first three replaced frames), and Strict with the 3x3 depth range test (a pixel also blends where frame t-1's centre depth lies in frame t's 3x3 depth range and frame t's in frame t-1's; DepthEarly on the first two replaced frames, whose flag becomes the depth result; DepthAll on every replaced frame).\r\n");
            if(StressScene())tool.ReportAddText("Scene: SMAA Temporal Stress Test, scenario "+m_sceneName+"\r\nUltra; fixed60; procedural state at time frame/60 s (ca89855 timeline); camera fixed unless the scenario moves it; native paired pattern On; camera/depth reprojection only, object motion vectors not connected. SS-Reference: 2x resolution, 3x3 grid, 8x MSAA, no history.\r\n");
            else if(m_bistroObject)tool.ReportAddText("Scene: bistro-object\r\nUltra; fixed60; Bistro camera still at play time 2.0 for all 240 frames; the MergedExterior triangles whose three vertices lie in the world box move as one object (offset = travel * (1 - cos(2 pi t)) / 2, t = (phase - 60) / 120 clamped to 0..1); native paired pattern On; camera/depth reprojection only, object motion vectors not connected. Shadow maps are not redrawn (static lights). SS-Reference: 2x resolution, 3x3 grid, 8x MSAA, no history.\r\n");
            else tool.ReportAddText(std::string("Scene: ")+(m_minecraft?"minecraft":"bistro")+"\r\nUltra; fixed60; still60/move120/still60 from play time 2.0; native paired pattern On; case17 pattern Off; camera/depth reprojection only.\r\n");
            static const char *phases[]={"Capture: RGB PNG every frame; production shaders only; no diagnostics.\r\n",
                "Smoke: PNG/query/readback Off; 30s precondition; 300 warmup; 240 frames x 1.\r\n",
                "Benchmark: PNG/query/readback Off; 30s precondition; 300 warmup; 4800 frames x 6 alternating repeats. History reset at each 240-frame loop.\r\n",
                "ProbeCapture: one frame of O-T2X-R after 60 warm-up frames; rows of the Bistro exterior meshes and (bistro-object) of the moved triangles, object at its phase-120 offset.\r\n"};
            tool.ReportAddText(phases[int(m_phase)]);
            tool.ReportAddText("timing columns: type,mode,run,metric,samples,mean_ms,median_ms,p95_ms,p99_ms,stddev_ms,slowest_one_percent_equivalent_fps\r\n");
            std::wstring report=tool.ReportGetDir();while(!report.empty()&&(report.back()==L'\\'||report.back()==L'/'))report.pop_back();
            static const wchar_t *dirs[]={L"/capture/",L"/smoke/",L"/timing/",L"/probe/"};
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
                    for(const auto name:{"WholeFrame","SMAA","SR_CameraVelocity","SF_Spatial","SR_Resolve"}) {
                        // Swap and Strict skip the velocity pass on still frames and the resolve on stage frames.
                        const bool mayBeZero=Current().replace&&(!strcmp(name,"SR_CameraVelocity")||!strcmp(name,"SR_Resolve"));
                        const double t=Time(name);if(!std::isfinite(t)||t<0||(t==0&&!mayBeZero))m_failed=true;
                        m_samples[name].push_back(t);m_samples[name+half].push_back(t);
                    }
                    m_samples["WallFrame"].push_back((now-m_lastTick)*1000.0);
                }
                ++m_frame;
                if(m_frame>=(m_phase==Phase::ProbeCapture?1:Capturing()?240:m_measureFrames)) {
                    if(!Capturing())for(auto& kv:m_samples)Summarize(tool,kv.first,kv.second);
                    if(++m_slot==int(m_modes.size())){m_slot=0;++m_run;}
                    if(m_run==(Capturing()?1:m_repeats)){Finish(tool);return;}Configure();
                }
            }
        }
        auto s=m_parent.GetSMAA();
        m_lastTick=now;const int phase=m_frame<0?0:m_frame%240;
        if(m_frame>=0&&phase==0)s->ResetTemporalHistory();
        // Stress scene: the scene state (and its fixed or panning camera) follows time frame/60 s, warm-up included.
        if(StressScene())m_parent.SetSMAATemporalStressTestState(m_stress,float(m_frame)/60.0f);
        else m_parent.GetFlythroughCameraController()->SetPlayTime(m_bistroObject?2.0f:2.0f+float(vaMath::Clamp(phase-60,0,120))/60.0f);
        if(m_bistroObject) {
            std::vector<std::string> rows;
            const bool ok=m_parent.SetBistroMovingObject(kBistroObjectBox,BistroObjectOffset(m_phase==Phase::ProbeCapture?120:phase),m_objectLogged?nullptr:&rows);
            // The exterior meshes are still loading on the first ticks: the setup is retried until warm-up frame -30.
            if(ok&&!m_objectLogged){for(const auto& r:rows)tool.ReportAddText(r+"\r\n");m_objectLogged=true;}
            if(!ok&&(m_objectLogged||m_frame>=-30)){for(const auto& r:rows)tool.ReportAddText(r+"\r\n");m_failed=true;tool.ReportAddText("Moving object setup failed.\r\n");Finish(tool);}
        }
    }
    void OnRender(AutoBenchTool&) override {}
    void OnRenderComparePoint(AutoBenchTool& tool,vaImageCompareTool&,vaRenderDeviceContext& ctx,const shared_ptr<vaTexture>& color,shared_ptr<vaPostProcess>&) override {
        if(m_done)return;m_rendered=true;const auto s=m_parent.GetSMAA();const auto c=Current();
        bool ok=s->GetAdaptiveSearch()==c.adaptive&&s->GetSelectedCross5()==c.cross5&&s->GetStillReplace()==c.replace&&s->GetStillPhaseCheck()==c.phaseCheck&&s->GetStillDepthRescue()==c.depth;
        const auto jitter=s->GetLastTemporalProjectionOffset();
        const bool stage=c.route!=Route::NativeT2XR&&!(jitter.x==0&&jitter.y==0);
        if(c.reference)ok=m_parent.Settings().CurrentAAOption==CMAA2Sample::AAType::SuperSampleReference;
        else {
            ok=ok&&m_parent.Settings().CurrentAAOption==CMAA2Sample::AAType::SMAA_T2x_Reprojected&&s->GetTemporalModeEnabled()&&s->GetTemporalReprojectionEnabled();
            ok=ok&&s->IsTemporalRoute(c.route);
            ok=ok&&((s->GetPresentedOutputOverride()!=nullptr)==(c.route!=Route::NativeT2XR));
            ok=ok&&(jitter.x==0&&jitter.y==0||abs(jitter.x)==.25f&&abs(jitter.y)==.25f)&&(!stage||c.replace);
            // Every stage frame is replaced; the check variant is set exactly on replaced frames of Strict.
            ok=ok&&s->LastFrameStillReplaced()==stage&&(!s->LastFrameVelocitySkipped()||c.replace);
            ok=ok&&((s->LastFrameStillPhaseVariant()!=0)==(c.phaseCheck&&stage));
            // The depth test runs on the replaced frames its mode names (the frame before a replaced frame is a still frame).
            ok=ok&&s->LastFrameStillDepth()==(c.depth==2?s->LastFrameStillPhaseVariant()!=0:c.depth==1&&s->LastFrameStillPhaseVariant()==2);
            // After the reset: the velocity pass is skipped on frames with the previous frame's camera, stage frames
            // start on the second of them, and Strict checks from the third replaced frame of a run.
            // (On the stress scene only object-motion keeps the camera fixed for all 240 frames; so does bistro-object.)
            const bool cameraFixed=m_bistroObject||m_stress==Stress::ObjectMotionDisocclusion;
            if(m_frame>=0&&(!StressScene()||cameraFixed)) {
                const int ph=m_frame%240,k=cameraFixed?ph-1:ph<=60?ph-1:ph-181;
                const bool same=ph!=0&&(cameraFixed||!MovingPhase(ph));
                ok=ok&&s->LastFrameVelocitySkipped()==(c.replace&&same)&&stage==(c.replace&&same&&k>=1);
                ok=ok&&s->LastFrameStillPhaseVariant()==(c.phaseCheck&&stage?(k>=3?1:2):0);
            }
            ok=ok&&(c.route==Route::NativeT2XR?(abs(jitter.x)==.25f&&abs(jitter.y)==.25f):true);
        }
        // Fixed output size within a run (the first rendered frame; the runner checks it against the requested
        // window size): a window/display change during a run invalidates captures and timing.
        if(m_width<0){m_width=int(color->GetSizeX());m_height=int(color->GetSizeY());}
        // The window state too (a fullscreen run that falls back to a window keeps its size but not its state).
        const int fullscreen=int(m_parent.GetApplication().GetFullscreenState());
        if(m_fullscreen<0)m_fullscreen=fullscreen;
        if(fullscreen!=m_fullscreen){ok=false;tool.ReportAddRowValues({"failed_window_state",c.name,std::to_string(m_frame),std::to_string(fullscreen),"FAIL"});}
        if(int(color->GetSizeX())!=m_width||int(color->GetSizeY())!=m_height){ok=false;tool.ReportAddRowValues({"failed_size",c.name,std::to_string(m_frame),std::to_string(color->GetSizeX()),std::to_string(color->GetSizeY()),"FAIL"});}
        if(!ok)tool.ReportAddRowValues({"failed_state",c.name,std::to_string(m_frame),"FAIL"});
        m_failed=m_failed||!ok;if(!Capturing()||m_frame<0)return;
        tool.ReportAddRowValues({"mode_check",c.name,std::to_string(m_frame),vaStringTools::Format("%.6f",jitter.x),vaStringTools::Format("%.6f",jitter.y),
            c.reference?"reference":s->LastFrameStillReplaced()?"still_replaced":"no_stage",s->LastFrameVelocitySkipped()?"velocity_skipped":"velocity_computed",
            std::to_string(s->LastFrameStillPhaseVariant()),ok?"PASS":"FAIL"});
        if(m_phase==Phase::ProbeCapture) {
            // Rectangles (pixels of the 1920x1061 still pose): scooter, left menu board, right menu board.
            std::vector<std::string> rows;
            m_parent.ProbeBistroExterior({vaVector4(1140,590,1260,720),vaVector4(780,610,850,730),vaVector4(1450,600,1520,690)},rows);
            for(const auto& r:rows)tool.ReportAddText(r+"\r\n");
        }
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
        {L"smaaColorBlendOptimizationSmoke",Phase::Smoke},{L"smaaColorBlendOptimizationBenchmark",Phase::Benchmark},
        {L"smaaColorBlendOptimizationProbeCapture",Phase::ProbeCapture}};
    for(const auto& p:parent.GetApplication().GetCommandLineParameters()) {
        for(const auto& command:commands) {
            if(_wcsicmp(p.first.c_str(),command.first)!=0)continue;
            std::wistringstream input(p.second);std::wstring scene,output;input>>scene>>output;
            using Stress=BenchItemColorBlendOptimization::Stress;
            const Stress stress=scene==L"thin-lines"?Stress::ThinLinesCameraPan:scene==L"object-motion"?Stress::ObjectMotionDisocclusion:
                scene==L"combined"?Stress::CombinedCameraAndObjectMotion:Stress::MaxValue;
            const bool bistroObject=scene==L"bistro-object";
            if((scene!=L"bistro"&&scene!=L"minecraft"&&!bistroObject&&stress==Stress::MaxValue)||output.empty()){VA_LOG_ERROR("Expected scene (bistro, minecraft, bistro-object, thin-lines, object-motion, combined) and output path without spaces");return;}
            if((stress!=Stress::MaxValue||bistroObject)&&command.second!=Phase::Capture&&command.second!=Phase::ProbeCapture){VA_LOG_ERROR("The stress scene and bistro-object are capture-only");return;}
            if(command.second==Phase::ProbeCapture&&scene!=L"bistro"&&!bistroObject){VA_LOG_ERROR("ProbeCapture is for bistro and bistro-object");return;}
            tool.AddTask(std::make_shared<BenchItemColorBlendOptimization>(parent,command.second,scene==L"minecraft",output,stress,bistroObject));return;
        }
    }
}
