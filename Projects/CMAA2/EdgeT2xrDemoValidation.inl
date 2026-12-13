// Validation harness for baseline/final-smaa-demo with Edge T2x-R (validation/final-smaa-demo-edge-t2xr only).
//   -improvedSmaaCapture "<bistro|minecraft|bistro-object|bistro-object-cam> <output dir>": the timeline of the research
//     captures of experiment/edge-t2xr-object-velocity (fixed 60 Hz, warm-up 60 frames at flythrough play time 2.0, then
//     still 60 / move 120 / still 60 frames from 2.0 to 4.0, history reset at frame 0, 1920x1061 window). bistro and
//     minecraft: SMAA 1X (O-1X = Ultra, O-High, O-Medium, O-Low), SMAA Adaptive (A-1X = Ultra, A-High, A-Medium,
//     A-Low) and SMAA Adaptive + Temporal at Ultra (AT-Ultra). bistro-object (camera at play time 2.0 throughout) and
//     bistro-object-cam (camera on the path above): the scooter of the research harness moves in phases 61..180,
//     AT-Ultra only. One RGB PNG of the final colour per frame. For AT-Ultra every frame's state must follow the
//     timeline: jitter on every frame, the camera velocity pass skipped on frames with the previous frame's camera,
//     the same-phase check from the second such frame in a row, the fused resolve from frame 1 after the reset, and
//     moving rigid objects only while the scooter moves.
//   -improvedSmaaS2x "<bistro|minecraft> <output dir>": the same timeline for the original SMAA S2x at the four
//     presets (O-S2X = Ultra, O-S2X-High, O-S2X-Medium, O-S2X-Low).

// bistro-object: the world box around the scooter at the still pose and its travel at the peak of the motion (phase 120,
// world metres), the same as experiment/edge-t2xr-object-velocity's harness.
static const vaBoundingBox kEdgeDemoObjectBox(vaVector3(-5.30f,-0.41f,0.234f),vaVector3(1.36f,1.48f,1.30f));
static const vaVector3 kEdgeDemoObjectTravel(0,-1.2f,0);
static vaVector3 EdgeDemoObjectOffset(int phase) {
    const float t=float(vaMath::Clamp(phase-60,0,120))/120.0f;
    return kEdgeDemoObjectTravel*(0.5f-0.5f*vaMath::Cos(2.0f*VA_PIf*t));
}

class BenchItemEdgeT2xrDemoValidation : public AutoBenchToolWorkItem {
    struct Mode {const char *name; CMAA2Sample::AAType aa; int preset;};
    std::vector<Mode> m_modes;
    bool m_minecraft,m_s2x,m_object,m_objectCam,m_objectLogged=false,m_started=false,m_done=false,m_failed=false,m_rendered=false;
    int m_slot=0,m_frame=-60,m_frames=240;
    double m_lastProgress=0;
    std::wstring m_output;
    const Mode& Current() const {return m_modes[m_slot];}
    // The camera equals the previous frame's: bistro-object in all frames but the reset, the others in phases 1..60 and 181..239.
    bool SameCamera(int f) const {return (m_object&&!m_objectCam)?(f%240!=0):(f%240!=0&&!(f%240>=61&&f%240<=180));}
    int StillRun(int f) const {int n=0;while(f>=0&&SameCamera(f)){++n;--f;}return n;}
    void Configure() {
        const auto& c=Current();auto s=m_parent.GetSMAA();
        s->CleanupTemporaryResources();
        s->GetSettings().Preset=(vaSMAAWrapper::Preset)c.preset;
        m_parent.Settings().CurrentAAOption=c.aa;
        s->ResetTemporalHistory();m_frame=-60;m_rendered=false;
        m_lastProgress=m_parent.GetApplication().GetTimeFromStart();
    }
    void Finish(AutoBenchTool& tool) {
        tool.ReportAddText(m_failed?"Aggregate: FAIL\r\n":"Aggregate: PASS\r\n");tool.ReportFinish();
        m_done=true;const_cast<vaApplicationBase&>(m_parent.GetApplication()).Quit();
    }
public:
    BenchItemEdgeT2xrDemoValidation(CMAA2Sample& parent,bool minecraft,std::wstring output,bool s2x,bool object,bool objectCam):
        AutoBenchToolWorkItem(parent),m_minecraft(minecraft),m_s2x(s2x),m_object(object||objectCam),m_objectCam(objectCam),m_output(output) {
        using AA=CMAA2Sample::AAType;
        if(s2x) {
            m_modes={{"O-S2X",AA::SMAA_S2x,vaSMAAWrapper::PRESET_ULTRA},{"O-S2X-High",AA::SMAA_S2x,vaSMAAWrapper::PRESET_HIGH},
                     {"O-S2X-Medium",AA::SMAA_S2x,vaSMAAWrapper::PRESET_MEDIUM},{"O-S2X-Low",AA::SMAA_S2x,vaSMAAWrapper::PRESET_LOW}};
            return;
        }
        if(m_object) {
            m_modes={{"AT-Ultra",AA::SMAA_AdaptiveTemporal,vaSMAAWrapper::PRESET_ULTRA}};
            return;
        }
        m_modes={{"O-1X",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA},{"O-High",AA::SMAA,vaSMAAWrapper::PRESET_HIGH},
                 {"O-Medium",AA::SMAA,vaSMAAWrapper::PRESET_MEDIUM},{"O-Low",AA::SMAA,vaSMAAWrapper::PRESET_LOW},
                 {"A-1X",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA},{"A-High",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_HIGH},
                 {"A-Medium",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_MEDIUM},{"A-Low",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_LOW},
                 {"AT-Ultra",AA::SMAA_AdaptiveTemporal,vaSMAAWrapper::PRESET_ULTRA}};
    }
    void Tick(AutoBenchTool& tool,float) override {
        const double now=m_parent.GetApplication().GetTimeFromStart();
        if(m_done)return;
        if(!m_started) {
            m_started=true;m_parent.GetSMAA()->GetSettings().Preset=vaSMAAWrapper::PRESET_ULTRA;
            m_parent.Settings().SceneChoice=m_minecraft?CMAA2Sample::SceneSelectionType::MinecraftLostEmpire:CMAA2Sample::SceneSelectionType::LumberyardBistro;
            m_parent.SetRequireDeterminism(true);m_parent.SetFixedDeltaTime(1.0f/60.0f);
            m_parent.PostProcessTonemap()->Settings().AutoExposureAdaptationSpeed=std::numeric_limits<float>::infinity();
            vaUIManager::GetInstance().SetVisible(false);vaUIManager::GetInstance().SetConsoleVisible(false);
            auto& app=const_cast<vaApplicationBase&>(m_parent.GetApplication());app.SetVsync(false);app.SetFramerateLimit(0);
            tool.ReportStart();
            tool.ReportAddText(std::string("Final SMAA demo (Edge T2x-R) validation (")+(m_s2x?"S2x capture":"capture")+"). Scene: "+(m_minecraft?"minecraft":m_objectCam?"bistro-object-cam":m_object?"bistro-object":"bistro")+"\r\n");
            if(m_object)tool.ReportAddText("The exterior triangles in the world box (scooter) move as one object, offset = (0,-1.2,0) m * (1 - cos(2 pi t)) / 2, t = (phase - 60) / 120 clamped to 0..1; shadow maps not redrawn.\r\n");
            tool.ReportAddText((m_object&&!m_objectCam)?"fixed60; warm-up 60; camera at play time 2.0 throughout; history reset at frame 0; one PNG per frame.\r\n"
                :"fixed60; warm-up 60 at play time 2.0; still60/move120/still60 from 2.0 to 4.0; history reset at frame 0; one PNG per frame.\r\n");
            std::wstring report=tool.ReportGetDir();while(!report.empty()&&(report.back()==L'\\'||report.back()==L'/'))report.pop_back();
            m_output+=std::wstring(m_s2x?L"/s2x/":L"/capture/")+std::wstring(m_minecraft?L"minecraft/":m_objectCam?L"bistro-object-cam/":m_object?L"bistro-object/":L"bistro/")+report.substr(report.find_last_of(L"\\/")+1)+L"/";
            tool.ReportAddRowValues({"capture_root",vaStringTools::SimpleNarrow(m_output)});
            Configure();
        }else {
            if(!m_rendered){if(now-m_lastProgress>90){m_failed=true;tool.ReportAddText("Render-readiness timeout.\r\n");Finish(tool);}return;}
            m_rendered=false;m_lastProgress=now;
            ++m_frame;
            if(m_frame>=m_frames) {
                if(++m_slot==int(m_modes.size())){Finish(tool);return;}
                Configure();
            }
        }
        const int phase=m_frame<0?0:m_frame%240;
        if(m_frame>=0&&phase==0)m_parent.GetSMAA()->ResetTemporalHistory();
        const float playTime=(m_object&&!m_objectCam)?2.0f:2.0f+float(vaMath::Clamp(phase-60,0,120))/60.0f;
        m_parent.GetFlythroughCameraController()->SetPlayTime(playTime);
        if(m_object) {
            std::vector<std::string> rows;
            const bool placed=m_parent.SetBistroMovingObject(kEdgeDemoObjectBox,EdgeDemoObjectOffset(phase),m_objectLogged?nullptr:&rows);
            // The exterior meshes are still loading on the first ticks: the setup is retried until warm-up frame -30.
            if(placed&&!m_objectLogged){for(const auto& r:rows)tool.ReportAddText(r+"\r\n");m_objectLogged=true;}
            if(!placed&&(m_objectLogged||m_frame>=-30)){for(const auto& r:rows)tool.ReportAddText(r+"\r\n");m_failed=true;tool.ReportAddText("Moving object setup failed.\r\n");Finish(tool);}
        }
    }
    void OnRender(AutoBenchTool&) override {}
    void OnRenderComparePoint(AutoBenchTool& tool,vaImageCompareTool&,vaRenderDeviceContext& ctx,const shared_ptr<vaTexture>& color,shared_ptr<vaPostProcess>&) override {
        if(m_done)return;m_rendered=true;const auto s=m_parent.GetSMAA();const auto& c=Current();
        const bool temporal=c.aa==CMAA2Sample::AAType::SMAA_AdaptiveTemporal,adaptive=temporal||c.aa==CMAA2Sample::AAType::SMAA_Adaptive;
        bool ok=m_parent.Settings().CurrentAAOption==c.aa&&s->GetSettings().Preset==c.preset&&s->GetAdaptiveSearch()==adaptive&&s->GetEdgeTemporal()==temporal;
        // Edge T2x-R jitters every frame, warm-up included; nothing temporal runs for the other options.
        ok=ok&&s->LastFrameCameraJittered()==temporal;
        const int moving=s->LastFrameMovingObjects();
        if(!temporal)ok=ok&&!s->LastFrameVelocitySkipped()&&!s->LastFramePhaseCheck()&&!s->LastFrameResolved()&&moving==0;
        if(temporal&&m_frame>=0) {
            const bool same=SameCamera(m_frame);const int ph=m_frame%240;
            ok=ok&&s->LastFrameVelocitySkipped()==same&&s->LastFrameResolved()==(ph>=1);
            // The same-phase check: from the second frame in a row with the previous frame's camera (frame t-2 then exists).
            ok=ok&&s->LastFramePhaseCheck()==(StillRun(m_frame)>=2);
            // Moving rigid objects while the scooter moves (phases 61..180; one frame of slack at each end for the order
            // of the scene tick).
            if(!m_object)ok=ok&&moving==0;
            else if(ph>=62&&ph<=180)ok=ok&&moving>0;
            else if(ph<=60||ph>=182)ok=ok&&moving==0;
            if(m_object&&(ph==61||ph==62||ph==180||ph==181))tool.ReportAddRowValues({"moving_objects",c.name,std::to_string(m_frame),std::to_string(moving)});
        }
        if(color->GetSizeX()!=1920||color->GetSizeY()!=1061){ok=false;tool.ReportAddRowValues({"failed_size",c.name,std::to_string(m_frame),std::to_string(color->GetSizeX()),std::to_string(color->GetSizeY()),"FAIL"});}
        if(!ok)tool.ReportAddRowValues({"failed_state",c.name,std::to_string(m_frame),"FAIL"});
        m_failed=m_failed||!ok;
        if(m_frame<0)return;
        tool.ReportAddRowValues({"mode_check",c.name,std::to_string(m_frame),s->LastFrameVelocitySkipped()?"velocity_skipped":"velocity_computed",
            s->LastFrameCameraJittered()?"jittered":"no_jitter",s->LastFramePhaseCheck()?"phase_check":"no_phase_check",std::to_string(moving),ok?"PASS":"FAIL"});
        const auto dir=m_output+vaStringTools::SimpleWiden(c.name)+L"/";vaFileTools::EnsureDirectoryExists(dir);
        if(!color->SaveToPNGFile(ctx,dir+vaStringTools::SimpleWiden(vaStringTools::Format("frame_%05d.png",m_frame))))m_failed=true;
    }
    bool IsDone(AutoBenchTool&) const override {return m_done;}
    float GetProgress() const override {return float(m_slot)/float(m_modes.size());}
};

static void QueueEdgeT2xrDemoValidation(CMAA2Sample& parent,AutoBenchTool& tool) {
    for(const auto& p:parent.GetApplication().GetCommandLineParameters()) {
        const bool capture=_wcsicmp(p.first.c_str(),L"improvedSmaaCapture")==0,s2x=_wcsicmp(p.first.c_str(),L"improvedSmaaS2x")==0;
        if(!capture&&!s2x)continue;
        std::wistringstream input(p.second);std::wstring scene,output;input>>scene>>output;
        const bool objectCam=scene==L"bistro-object-cam",object=scene==L"bistro-object"||objectCam;
        if(object&&s2x){VA_LOG_ERROR("bistro-object scenes are for -improvedSmaaCapture only");return;}
        if((scene!=L"bistro"&&scene!=L"minecraft"&&!object)||output.empty()){VA_LOG_ERROR("Expected scene and output path without spaces");return;}
        tool.AddTask(std::make_shared<BenchItemEdgeT2xrDemoValidation>(parent,scene==L"minecraft",output,s2x,object&&!objectCam,objectCam));return;
    }
}
