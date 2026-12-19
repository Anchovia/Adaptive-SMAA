// Validation harness for baseline/final-smaa-demo (validation/final-smaa-demo-equivalence only).
//   -improvedSmaaCapture "<bistro|minecraft> <output dir>": the timeline of the research captures
//     (fixed 60 Hz, warm-up 60 frames at flythrough play time 2.0, then still 60 / move 120 / still 60 frames
//     from 2.0 to 4.0, history reset at frame 0, 1920x1061 window) for SMAA 1X (O-1X = Ultra, O-High, O-Medium,
//     O-Low), SMAA Adaptive (A-1X = Ultra, A-High, A-Medium, A-Low) and SMAA Adaptive + Temporal (AT-Ultra,
//     AT-High, AT-Medium, AT-Low). One RGB PNG of the final colour per frame. For the temporal item every
//     frame's still-phase state (velocity pass skipped, camera jittered, replaced-frame variant) must follow the
//     timeline: after the reset or a stop, frame 1 skips the velocity pass, frames 2 and 3 are replaced with
//     the depth test and the later still frames with the same-phase colour check.
//     The list starts with the supersample reference SS-REF (2x resolution, 3x3 grid, 8x MSAA, no history).
//   -improvedSmaaCapture "bistro-object <output dir>": moving-object ghost check (validation/edge-t2xr-quality). The
//     Bistro camera stays at play time 2.0 for all 240 frames (history reset at frame 0) and the exterior triangles in
//     kBistroObjectBox (the scooter: the four vespa materials) move as one object in phases 61..180, as on
//     experiment/still-phase-bistro-moving-object (16e5985). Shadow maps are not redrawn (static lights).
//   -improvedSmaaCapture "bistro-object-cam <output dir>": the same scooter motion over the Bistro camera path (still 60 /
//     move 120 / still 60 from play time 2.0 to 4.0), so the camera and the scooter move in the same frames 61..180
//     (experiment/edge-t2xr-moving-ghost).
//   Modes ending in -OV add object motion vectors (vaSMAAWrapper::SetObjectMotionVectors): the scooter's velocity from its
//     current and previous world transforms over the camera velocity (experiment/edge-t2xr-object-velocity).
//   -improvedSmaaS2x "<bistro|minecraft> <output dir>": the same timeline for the original SMAA S2x at the four
//     presets (O-S2X = Ultra, O-S2X-High, O-S2X-Medium, O-S2X-Low). Used to compare builds with and without the
//     stencil clear of the original SMAA paths.
//   -improvedSmaaShowcase "<bistro|minecraft> <output dir>": UI shown, SMAA Adaptive + Temporal (then
//     SMAA 1X for comparison) at Ultra while the flythrough moves from play time 2.0 at normal speed. Saves
//     the displayed back buffer with the UI and the final colour at frames 0, 60, 120, 180 and 239.
//   -improvedSmaaMicro "<bistro|minecraft> <output dir>": small mouse movements as the demo makes them at about
//     1000 FPS. The camera is held at the flythrough pose of play time 2.0 and only its yaw changes, computed the
//     way vaCameraControllerFreeFlight does it: one mouse count adds 0.5 * 0.005 rad to an accumulator, each frame
//     takes the share 1 - exp(-200 * 0.001) of it and the yaw is rounded to 1e-5 rad (so the tail of a movement
//     stops and the camera is exactly still again). Frames 0..479 (fixed 60 Hz tick, history reset at frame 0,
//     after 60 warm-up frames at yaw 0): still 0..59; one count at 60, 100 and 140; four counts at 180; one count
//     every 8 frames over 300..419 (a slow drag); still after the last tail. Modes: the supersample reference
//     (SS-REF), SMAA 1x (O-1X), SMAA + T2x (O-T2X), SMAA + T2x-R (O-T2X-R), SMAA + Improved (O-SEL) and SMAA
//     Adaptive + Improved (A-SEL), all Ultra. Each frame's yaw and whether the camera equals the previous frame's
//     are written to the report.
// Diagnostic for the rare abort at startup: when abort() runs (std::terminate, a pure virtual call, ...), append
// the aborting thread's return addresses (relative to the module base) to abort_stack.txt in the working folder.
// Symbolize with llvm-symbolizer --obj=CMAA2.exe --relative-address.
#include <csignal>
#include <deque>
#include <map>
#include <cmath>
#include <algorithm>
static void ImprovedSmaaAbortStack(const char *why) {
    void *frames[62];const USHORT count=CaptureStackBackTrace(0,62,frames,nullptr);
    FILE *file=nullptr;if(fopen_s(&file,"abort_stack.txt","a")!=0||file==nullptr)return;
    const char *base=(const char*)GetModuleHandleW(nullptr);
    fprintf(file,"%s thread %lu main_thread %d\n",why,GetCurrentThreadId(),vaThreading::IsMainThread()?1:0);
    for(USHORT i=0;i<count;i++)fprintf(file,"0x%llx\n",(unsigned long long)((const char*)frames[i]-base));
    fclose(file);
}
static void ImprovedSmaaInstallAbortStack() {
    signal(SIGABRT,[](int){ImprovedSmaaAbortStack("SIGABRT");});
    _set_purecall_handler([](){ImprovedSmaaAbortStack("purecall");abort();});
}

// bistro-object: the world box around the scooter at the still pose (found with ProbeCapture on 16e5985; material vespa)
// and its travel at the peak of the motion (phase 120, world metres): 1.2 m to the left on screen (world -y), behind the
// bollard in front of it (about 134 px, at most 3.5 px per frame).
static const vaBoundingBox kBistroObjectBox(vaVector3(-5.30f,-0.41f,0.234f),vaVector3(1.36f,1.48f,1.30f));
static const vaVector3 kBistroObjectTravel(0,-1.2f,0);
static vaVector3 BistroObjectOffset(int phase) {
    const float t=float(vaMath::Clamp(phase-60,0,120))/120.0f;
    return kBistroObjectTravel*(0.5f-0.5f*vaMath::Cos(2.0f*VA_PIf*t));
}

class BenchItemImprovedSmaaValidation : public AutoBenchToolWorkItem {
    // temporal: -1 off, else vaSMAAWrapper::Temporal (0 T2x, 1 T2x Reprojected, 2 Selected + Cross5, 3 T2x-R Fast)
    // noSkip: T2x-R Fast with the velocity pass on every frame (validation only).
    // edge: Edge T2x-R selection, 0 both sides of an edge, 1 3x3 neighbourhood, 2 both sides + jitter-consistent detail, 3 the same with a cross range, 4 with a difference band, 5 band + same-phase check, 6 the same check also with a moving camera, 7 variant 6 with the reverse test, 8 variant 5 with a two-sided history test in the other frames, 9 both tests of 7 and 8 (validation only).
    // objVel: object motion vectors over the camera velocity (SetObjectMotionVectors; the -OV modes, never called -R).
    // jitterOff: T2x-R and Edge T2x-R without the paired projection jitter and with SMAA 1X's subsample indices (SetTemporalPatternOff; the -JO modes).
    struct Mode {const char *name; CMAA2Sample::AAType aa; int preset; int temporal=-1; bool noSkip=false; int edge=0; bool objVel=false; int impl=0; bool jitterOff=false;};
    std::vector<Mode> m_modes;
    bool m_showcase,m_minecraft,m_s2x,m_micro=false,m_started=false,m_done=false,m_failed=false,m_rendered=false;
    bool m_object=false,m_objectLogged=false;   // bistro-object: camera still for all frames, the scooter moves
    bool m_objectCam=false;   // bistro-object-cam: the scooter moves and the camera follows the Bistro path
    std::string m_only;   // IMPROVED_SMAA_ONLY
    // -improvedSmaaMicro: yaw per frame, the base pose and whether it has been taken from the flythrough.
    std::vector<float> m_yaw;
    bool m_basePose=false;vaVector3 m_basePosition;vaQuaternion m_baseOrientation;
    bool SameCamera(int f) const {return m_micro?(f>0&&m_yaw[f]==m_yaw[f-1]):(m_object&&!m_objectCam)?(f%240!=0):(f%240!=0&&!(f%240>=61&&f%240<=180));}
    // Consecutive frames with the previous frame's camera, ending at f.
    int StillRun(int f) const {int n=0;while(f>=0&&SameCamera(f)){++n;--f;}return n;}
    int m_slot=0,m_frame=-60,m_frames=240;
    double m_lastProgress=0;
    std::wstring m_output;
    const Mode& Current() const {return m_modes[m_slot];}
    static bool Saved(int frame) {return frame==0||frame==60||frame==120||frame==180||frame==239;}
    void Configure() {
        const auto& c=Current();auto s=m_parent.GetSMAA();
        s->CleanupTemporaryResources();
        s->GetSettings().Preset=(vaSMAAWrapper::Preset)c.preset;
        s->GetSettings().TemporalEnabled=c.temporal>=0;
        if(c.temporal>=0)s->GetSettings().TemporalMethod=(vaSMAAWrapper::Temporal)c.temporal;
        s->SetFusedStillSkipDisabled(c.noSkip);s->SetFusedEdgeVariant(c.edge);s->SetFusedEdgeImpl(c.impl);s->SetObjectMotionVectors(c.objVel);s->SetTemporalPatternOff(c.jitterOff);
        m_parent.Settings().CurrentAAOption=c.aa;
        s->ResetTemporalHistory();m_frame=-60;m_rendered=false;
        m_lastProgress=m_parent.GetApplication().GetTimeFromStart();
    }
    void Finish(AutoBenchTool& tool) {
        tool.ReportAddText(m_failed?"Aggregate: FAIL\r\n":"Aggregate: PASS\r\n");tool.ReportFinish();
        m_done=true;const_cast<vaApplicationBase&>(m_parent.GetApplication()).Quit();
    }
public:
    BenchItemImprovedSmaaValidation(CMAA2Sample& parent,bool showcase,bool minecraft,std::wstring output,bool s2x=false,bool micro=false,bool object=false,bool objectCam=false):
        AutoBenchToolWorkItem(parent),m_showcase(showcase),m_minecraft(minecraft),m_s2x(s2x),m_micro(micro),m_object(object||objectCam),m_objectCam(objectCam),m_output(output) {
        using AA=CMAA2Sample::AAType;
        // Declared first so that they also apply to the lists below that return early (micro).
        // IMPROVED_SMAA_QUICK=1: the first mode only and 12 frames, for startup trials that exit normally.
        char quick[8]={};const bool isQuick=GetEnvironmentVariableA("IMPROVED_SMAA_QUICK",quick,sizeof(quick))>0&&quick[0]=='1';
        struct Quick{BenchItemImprovedSmaaValidation& item;bool on;~Quick(){if(on){item.m_modes.resize(1);item.m_frames=12;}}} applyQuick{*this,isQuick};
        // IMPROVED_SMAA_ONLY=<name,name,...>: only these modes of the list (for short trials; the report records them).
        struct Only{BenchItemImprovedSmaaValidation& item;~Only(){
            char only[512]={};if(GetEnvironmentVariableA("IMPROVED_SMAA_ONLY",only,sizeof(only))==0)return;
            const std::string list=std::string(",")+only+",";std::vector<Mode> kept;
            for(const auto& m:item.m_modes)if(list.find(std::string(",")+m.name+",")!=std::string::npos)kept.push_back(m);
            item.m_modes=kept;item.m_only=only;}} applyOnly{*this};
        if(micro) {
            m_frames=480;
            m_modes={{"SS-REF",AA::SuperSampleReference,vaSMAAWrapper::PRESET_ULTRA},{"O-1X",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA},
                     {"O-T2X",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,0},{"O-T2X-R",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,1},
                     {"O-SEL",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,2},{"A-SEL",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,2},
                     {"O-FR",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,3},{"A-FR",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,3},
                     {"O-ER",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4},{"A-ER",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4},
                     {"O-ER3",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,1},{"A-ER3",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,1},
                     {"O-ERD",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,2},{"A-ERD",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,2},
                     {"O-ERD5",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,3},{"A-ERD5",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,3},
                     {"O-ERDB",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,4},{"A-ERDB",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,4},
                     // Edge T2x-R (difference band) with the same-phase colour check while the camera stays
                     {"O-ERSP",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5},{"A-ERSP",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5},
                     // ... and the reprojected same-phase check in frames whose camera moved in t-2..t (experiment/edge-t2xr-moving-ghost)
                     {"O-ERSM",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,6},{"A-ERSM",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,6},
                     {"O-ERSW",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,7},{"A-ERSW",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,7},
                     {"O-ERSH",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,8},{"A-ERSH",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,8},
                     {"O-ERSC",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,9},{"A-ERSC",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,9},
                     // with object motion vectors (experiment/edge-t2xr-object-velocity)
                     {"O-T2X-OV",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,1,false,0,true},{"A-T2X-OV",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,1,false,0,true},
                     {"O-ERSP-OV",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,true},{"A-ERSP-OV",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5,true},
                     {"O-ERSC-OV",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,9,true},{"A-ERSC-OV",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,9,true},
                     // PH and the jitter-off ablation (experiment/aersp-ov-ph, experiment/aersp-ov-ph-jitter-off)
                     {"O-ERSP-OV-PH",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,true,9},{"A-ERSP-OV-PH",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5,true,9},
                     {"O-T2X-R-JO",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,1,false,0,false,0,true},{"A-T2X-R-JO",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,1,false,0,false,0,true},
                     {"O-ERSP-OV-PH-JO",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,true,9,true},{"A-ERSP-OV-PH-JO",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5,true,9,true},
                     // experiment/aersp-ov-ph-ablation: A-ERSP-OV-PH without one part each; jitter is A-ERSP-OV-PH-JO and PH is A-ERSP-OV.
                     // ERDB has no same-phase check, ERSP-PH no object velocity, ERSP-OV-NP no previous-edge test (so no flag either);
                     // A-ERDB-OV checks that PH leaves ERDB-OV unchanged as it does ERSP-OV
                     {"A-ERDB-OV-PH",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,4,true,9},{"A-ERDB-OV",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,4,true},
                     {"A-ERSP-PH",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,9},{"A-ERSP-OV-NP",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5,true,4},
                     // experiment/aersp-ov-fr-comparison: T2x-R Fast (no edge selection) with object velocity, and with the same-phase check too
                     {"A-FR-OV",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,3,false,0,true},{"A-FR-SP-OV",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,3,false,5,true},
                     // experiment/afr-ov-ablation: A-FR-OV with the camera velocity pass on still frames too (no skip);
                     // without object velocity it is A-FR, without the fused resolve (and so without the skip) A-T2X-OV
                     {"A-FR-OV-NS",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,3,true,0,true}};
            // vaCameraControllerFreeFlight at 1000 FPS (deltaTime 0.001): rotation speed 0.5, 0.005 rad per unit,
            // smoothing rate 200, yaw rounded to 5 decimals.
            const float perCount=0.5f*0.005f,share=vaMath::TimeIndependentLerpF(0.001f,200.0f);
            float accum=0.0f,yaw=0.0f;
            for(int f=0;f<m_frames;f++) {
                int counts=(f==60||f==100||f==140)?1:(f==180)?4:(f>=300&&f<420&&(f-300)%8==0)?1:0;
                accum+=counts*perCount;
                const float step=share*accum;accum=(1-share)*accum;
                yaw=vaMath::Round((yaw+step)*100000.0f)/100000.0f;
                m_yaw.push_back(yaw);
            }
            return;
        }
        if(s2x) {
            m_modes={{"O-S2X",AA::SMAA_S2x,vaSMAAWrapper::PRESET_ULTRA},{"O-S2X-High",AA::SMAA_S2x,vaSMAAWrapper::PRESET_HIGH},
                     {"O-S2X-Medium",AA::SMAA_S2x,vaSMAAWrapper::PRESET_MEDIUM},{"O-S2X-Low",AA::SMAA_S2x,vaSMAAWrapper::PRESET_LOW}};
            return;
        }
        if(showcase) {
            m_modes={{"A-SEL",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,2},{"O-1X",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA}};
            return;
        }
        m_modes={{"SS-REF",AA::SuperSampleReference,vaSMAAWrapper::PRESET_ULTRA},
                 {"O-1X",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA},{"O-High",AA::SMAA,vaSMAAWrapper::PRESET_HIGH},
                 {"O-Medium",AA::SMAA,vaSMAAWrapper::PRESET_MEDIUM},{"O-Low",AA::SMAA,vaSMAAWrapper::PRESET_LOW},
                 {"A-1X",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA},{"A-High",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_HIGH},
                 {"A-Medium",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_MEDIUM},{"A-Low",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_LOW},
                 // spatial x temporal at Ultra: O = SMAA, A = SMAA Adaptive; T2X, T2X-R, SEL = the three Temporal methods
                 {"O-T2X",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,0},{"O-T2X-R",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,1},{"O-SEL",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,2},
                 {"A-T2X",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,0},{"A-T2X-R",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,1},{"A-SEL",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,2},
                 {"A-SEL-High",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_HIGH,2},{"A-SEL-Medium",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_MEDIUM,2},{"A-SEL-Low",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_LOW,2},
                 // T2x-R Fast (fused resolve, still frames without the velocity pass) and the fused resolve alone
                 {"O-FR",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,3},{"O-FR-NS",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,3,true},{"A-FR",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,3},
                 // Edge T2x-R (the T2x-R Fast resolve only next to SMAA edges, jitter on in every frame)
                 {"O-ER",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4},{"A-ER",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4},
                 {"O-ER3",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,1},{"A-ER3",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,1},
                     {"O-ERD",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,2},{"A-ERD",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,2},
                     {"O-ERD5",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,3},{"A-ERD5",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,3},
                     {"O-ERDB",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,4},{"A-ERDB",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,4},
                     // Edge T2x-R (difference band) with the same-phase colour check while the camera stays
                     {"O-ERSP",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5},{"A-ERSP",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5},
                     // ... and the reprojected same-phase check in frames whose camera moved in t-2..t (experiment/edge-t2xr-moving-ghost)
                     {"O-ERSM",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,6},{"A-ERSM",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,6},
                     {"O-ERSW",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,7},{"A-ERSW",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,7},
                     {"O-ERSH",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,8},{"A-ERSH",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,8},
                     {"O-ERSC",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,9},{"A-ERSC",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,9},
                     // with object motion vectors (experiment/edge-t2xr-object-velocity)
                     {"O-T2X-OV",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,1,false,0,true},{"A-T2X-OV",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,1,false,0,true},
                     {"O-ERSP-OV",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,true},{"A-ERSP-OV",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5,true},
                     {"O-ERSC-OV",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,9,true},{"A-ERSC-OV",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,9,true},
                     // ERSP-OV whose selected pixels outside the still check mix in the accumulated history (experiment/aersp-ov-thin-line-history):
                     // AC with the Cross5 weight, A8 with the fixed weight 0.8
                     {"O-ERSP-OV-AC",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,10,true},{"A-ERSP-OV-AC",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,10,true},
                     {"O-ERSP-OV-A8",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,11,true},{"A-ERSP-OV-A8",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,11,true},
                     // ... with the weight from T2x-R's velocity alphas (experiment/aersp-ov-history-cheap): AV Catmull-Rom history, AB bilinear
                     {"O-ERSP-OV-AV",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,13,true},{"A-ERSP-OV-AV",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,13,true},
                     {"O-ERSP-OV-AB",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,14,true},{"A-ERSP-OV-AB",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,14,true},
                     // ... whose first moving frame after a still one resolves as ERSP and restarts the accumulation
                     {"O-ERSP-OV-AVR",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,15,true},{"A-ERSP-OV-AVR",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,15,true},
                     {"O-ERSP-OV-ABR",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,16,true},{"A-ERSP-OV-ABR",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,16,true},
                     // ... AVR with the linear mix, and accumulating only where the jitter phases differ by 16 or 32 levels (experiment/aersp-ov-history-linear)
                     {"O-ERSP-OV-AVL",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,18,true},{"A-ERSP-OV-AVL",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,18,true},
                     {"O-ERSP-OV-AVLG16",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,19,true},{"A-ERSP-OV-AVLG16",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,19,true},
                     {"O-ERSP-OV-AVLG32",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,20,true},{"A-ERSP-OV-AVLG32",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,20,true},
                     // ... gate at 64 levels, and keeping this frame's colour past 32 levels without accumulation (experiment/aersp-ov-history-gate-sweep)
                     {"O-ERSP-OV-AVLG64",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,21,true},{"A-ERSP-OV-AVLG64",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,21,true},
                     {"O-ERSP-OV-RJ32",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,22,true},{"A-ERSP-OV-RJ32",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,22,true},
                     // ... AVLG32 whose accumulation carries on for 4 frames after the gate, or 4 or 8 frames on thin lines (experiment/aersp-ov-history-thin-chain)
                     {"O-ERSP-OV-AVLG32C4",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,23,true},{"A-ERSP-OV-AVLG32C4",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,23,true},
                     {"O-ERSP-OV-AVLG32T4",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,24,true},{"A-ERSP-OV-AVLG32T4",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,24,true},
                     {"O-ERSP-OV-AVLG32T8",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,25,true},{"A-ERSP-OV-AVLG32T8",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,25,true},
                     {"O-ERSP-OV-AVLG32W8",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,26,true},{"A-ERSP-OV-AVLG32W8",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,26,true},
                     {"O-ERSP-OV-AVLG32F8",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,27,true},{"A-ERSP-OV-AVLG32F8",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,27,true},
                     {"O-ERSP-OV-AVLG32S8",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,28,true},{"A-ERSP-OV-AVLG32S8",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,28,true},
                     {"O-ERSP-OV-AVLG32L8",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,29,true},{"A-ERSP-OV-AVLG32L8",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,29,true},
                     {"O-ERSP-OV-AVLG32RD",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,30,true},{"A-ERSP-OV-AVLG32RD",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,30,true},
                     {"O-ERSP-OV-AVLG32TF",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,31,true},{"A-ERSP-OV-AVLG32TF",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,31,true},
                     // ERSP selection cost (experiment/edge-t2xr-selection-cost): G gathers, O band first, GO both (the same
                     // pixels as ERSP); diagnostics NP without the previous edges, SO selection without resolve; 50 = ERSP as ps_5_0 (control for G, GO)
                     {"O-ERSP-G",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,1},{"A-ERSP-G",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,1},
                     {"O-ERSP-O",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,2},{"A-ERSP-O",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,2},
                     {"O-ERSP-GO",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,3},{"A-ERSP-GO",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,3},
                     {"O-ERSP-NP",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,4},{"O-ERSP-SO",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,5},
                     {"O-ERSP-50",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,6},{"A-ERSP-50",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,6},
                     // Fewer reads (experiment/ersp-fewer-reads): VD reuses SMAA's velocity read, BW selects by the blending
                     // weights, PH reads the previous frame's selection flag; VDPH and ALL combine them
                     {"O-FR-VD",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,3,false,0,false,7},{"O-ERSP-VD",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,7},
                     {"O-ERSP-BW",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,8},{"O-ERSP-PH",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,9},
                     {"O-ERSP-VDPH",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,10},{"O-ERSP-ALL",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,11},
                     // experiment/aersp-ov-ph: ERSP-OV with the previous selection flag (PH, edgeImpl 9)
                     {"O-ERSP-OV-PH",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,true,9},{"A-ERSP-OV-PH",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5,true,9},
                     // experiment/aersp-ov-ph-jitter-off: T2x-R and ERSP-OV-PH without the paired projection jitter (SMAA 1X's subsample
                     // indices); history, velocity, resolve and selection unchanged
                     {"O-T2X-R-JO",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,1,false,0,false,0,true},{"A-T2X-R-JO",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,1,false,0,false,0,true},
                     {"O-ERSP-OV-PH-JO",AA::SMAA,vaSMAAWrapper::PRESET_ULTRA,4,false,5,true,9,true},{"A-ERSP-OV-PH-JO",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5,true,9,true},
                     // experiment/aersp-ov-ph-ablation: A-ERSP-OV-PH without one part each; jitter is A-ERSP-OV-PH-JO and PH is A-ERSP-OV.
                     // ERDB has no same-phase check, ERSP-PH no object velocity, ERSP-OV-NP no previous-edge test (so no flag either);
                     // A-ERDB-OV checks that PH leaves ERDB-OV unchanged as it does ERSP-OV
                     {"A-ERDB-OV-PH",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,4,true,9},{"A-ERDB-OV",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,4,true},
                     {"A-ERSP-PH",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5,false,9},{"A-ERSP-OV-NP",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,4,false,5,true,4},
                     // experiment/aersp-ov-fr-comparison: T2x-R Fast (no edge selection) with object velocity, and with the same-phase check too
                     {"A-FR-OV",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,3,false,0,true},{"A-FR-SP-OV",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,3,false,5,true},
                     // experiment/afr-ov-ablation: A-FR-OV with the camera velocity pass on still frames too (no skip);
                     // without object velocity it is A-FR, without the fused resolve (and so without the skip) A-T2X-OV
                     {"A-FR-OV-NS",AA::SMAA_Adaptive,vaSMAAWrapper::PRESET_ULTRA,3,true,0,true}};
    }
    void Tick(AutoBenchTool& tool,float) override {
        const double now=m_parent.GetApplication().GetTimeFromStart();
        if(m_done)return;
        if(!m_started) {
            m_started=true;m_parent.GetSMAA()->GetSettings().Preset=vaSMAAWrapper::PRESET_ULTRA;
            m_parent.Settings().SceneChoice=m_minecraft?CMAA2Sample::SceneSelectionType::MinecraftLostEmpire:CMAA2Sample::SceneSelectionType::LumberyardBistro;
            m_parent.SetRequireDeterminism(true);m_parent.SetFixedDeltaTime(1.0f/60.0f);
            m_parent.PostProcessTonemap()->Settings().AutoExposureAdaptationSpeed=std::numeric_limits<float>::infinity();
            vaUIManager::GetInstance().SetVisible(m_showcase);vaUIManager::GetInstance().SetConsoleVisible(false);
            auto& app=const_cast<vaApplicationBase&>(m_parent.GetApplication());app.SetVsync(false);app.SetFramerateLimit(0);
            tool.ReportStart();
            tool.ReportAddText(std::string("Final SMAA demo validation (")+(m_showcase?"showcase":m_s2x?"S2x capture":m_micro?"micro-motion capture":"capture")+"). Scene: "+(m_minecraft?"minecraft":m_objectCam?"bistro-object-cam":m_object?"bistro-object":"bistro")+"\r\n");
            if(m_objectCam)tool.ReportAddText("bistro-object-cam: the Bistro camera path (still60/move120/still60 from play time 2.0 to 4.0) and the scooter of bistro-object moving in the same frames (offset = (0,-1.2,0) m * (1 - cos(2 pi t)) / 2, t = (phase - 60) / 120 clamped to 0..1); camera/depth reprojection only, no object motion vectors; shadow maps not redrawn.\r\n");
            else if(m_object)tool.ReportAddText("bistro-object: camera still at play time 2.0 for all 240 frames; the exterior triangles in the world box (scooter) move as one object, offset = (0,-1.2,0) m * (1 - cos(2 pi t)) / 2, t = (phase - 60) / 120 clamped to 0..1; camera/depth reprojection only, no object motion vectors; shadow maps not redrawn.\r\n");
            if(!m_only.empty())tool.ReportAddText("Modes limited by IMPROVED_SMAA_ONLY: "+m_only+"\r\n");
            if(m_micro) {
                const auto camera=m_parent.Camera();
                tool.ReportAddText(vaStringTools::Format("Micro-motion: yaw of the play time 2.0 pose, free-flight smoothing at 1000 FPS; YFOV %.6f rad, height 1061; one mouse count 0.0025 rad.\r\n",camera->GetYFOV()));
                for(int f=0;f<m_frames;f++)tool.ReportAddRowValues({"camera",std::to_string(f),vaStringTools::Format("%.5f",m_yaw[f]),SameCamera(f)?"same":"moved"});
            }
            tool.ReportAddText(m_showcase?"UI shown; flythrough from play time 2.0 at normal speed after 60 warm-up frames; back buffer with UI and final colour at frames 0/60/120/180/239.\r\n"
                :(m_object&&!m_objectCam)?"fixed60; warm-up 60; camera at play time 2.0 throughout; history reset at frame 0; one PNG per frame.\r\n"
                :"fixed60; warm-up 60 at play time 2.0; still60/move120/still60 from 2.0 to 4.0; history reset at frame 0; one PNG per frame.\r\n");
            std::wstring report=tool.ReportGetDir();while(!report.empty()&&(report.back()==L'\\'||report.back()==L'/'))report.pop_back();
            m_output+=std::wstring(m_showcase?L"/showcase/":m_s2x?L"/s2x/":m_micro?L"/micro/":L"/capture/")+std::wstring(m_minecraft?L"minecraft/":m_objectCam?L"bistro-object-cam/":m_object?L"bistro-object/":L"bistro/")+report.substr(report.find_last_of(L"\\/")+1)+L"/";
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
        if(m_frame>=0&&(m_micro?m_frame==0:phase==0))m_parent.GetSMAA()->ResetTemporalHistory();
        if(m_micro) {
            // The pose of play time 2.0 is taken once, after the flythrough has drawn it; from then on the harness
            // sets the pose and no controller is attached.
            auto camera=m_parent.Camera();
            if(!m_basePose&&m_frame>-60){m_basePosition=camera->GetPosition();m_baseOrientation=camera->GetOrientation();m_basePose=true;m_parent.SetValidationManualCamera(true);}
            if(!m_basePose){m_parent.GetFlythroughCameraController()->SetPlayTime(2.0f);return;}
            const float yaw=m_frame<0?0.0f:m_yaw[m_frame];
            camera->SetPosition(m_basePosition);
            camera->SetOrientation(m_baseOrientation*vaQuaternion::RotationAxis(vaVector3(0.0f,0.0f,1.0f),yaw));
            return;
        }
        const float playTime=m_showcase?2.0f+float(phase)/60.0f:(m_object&&!m_objectCam)?2.0f:2.0f+float(vaMath::Clamp(phase-60,0,120))/60.0f;
        m_parent.GetFlythroughCameraController()->SetPlayTime(playTime);
        if(m_object) {
            std::vector<std::string> rows;
            const bool placed=m_parent.SetBistroMovingObject(kBistroObjectBox,BistroObjectOffset(m_frame<0?0:phase),m_objectLogged?nullptr:&rows);
            // The exterior meshes are still loading on the first ticks: the setup is retried until warm-up frame -30.
            if(placed&&!m_objectLogged){for(const auto& r:rows)tool.ReportAddText(r+"\r\n");m_objectLogged=true;}
            if(!placed&&(m_objectLogged||m_frame>=-30)){for(const auto& r:rows)tool.ReportAddText(r+"\r\n");m_failed=true;tool.ReportAddText("Moving object setup failed.\r\n");Finish(tool);}
        }
    }
    void OnRender(AutoBenchTool&) override {}
    void OnRenderComparePoint(AutoBenchTool& tool,vaImageCompareTool&,vaRenderDeviceContext& ctx,const shared_ptr<vaTexture>& color,shared_ptr<vaPostProcess>&) override {
        if(m_done)return;m_rendered=true;const auto s=m_parent.GetSMAA();const auto& c=Current();
        const bool improved=c.temporal==2,native=c.temporal==0||c.temporal==1||c.temporal==3||c.temporal==4,adaptive=c.aa==CMAA2Sample::AAType::SMAA_Adaptive;
        const bool skips=improved||((c.temporal==3||c.temporal==4)&&!c.noSkip);   // the velocity pass is skipped on frames with the previous frame's camera
        bool ok=m_parent.Settings().CurrentAAOption==c.aa&&s->GetSettings().Preset==c.preset
            &&s->GetAdaptiveSearch()==adaptive&&s->GetTemporalActive()==(c.temporal>=0)&&((s->GetPresentedOutputOverride()!=nullptr)==improved);
        // T2x and T2x Reprojected jitter every frame, warm-up included.
        if(native)ok=ok&&s->LastFrameCameraJittered()!=c.jitterOff&&(skips||!s->LastFrameVelocitySkipped())&&s->LastFrameStillVariant()==0;
        // Still phase of the capture timeline: the camera equals the previous frame's in phases 1..60 and 181..239.
        // k counts those frames after the reset or the stop: the jitter starts at k = 1 (the second such frame), the
        // first two replaced frames test the depth (variant 2) and the later ones compare colours (variant 1).
        if(!m_showcase&&m_frame>=0&&c.aa!=CMAA2Sample::AAType::SuperSampleReference) {
            const bool same=SameCamera(m_frame);const int k=StillRun(m_frame)-1;const bool stage=improved&&same&&k>=1;
            ok=ok&&s->LastFrameVelocitySkipped()==(skips&&same)&&s->LastFrameCameraJittered()==(stage||(native&&!c.jitterOff))&&s->LastFrameStillVariant()==(stage?(k>=3?1:2):0);
            // Edge T2x-R (and T2x-R Fast with edge 5) with the same-phase check: from the second frame in a row with the previous frame's camera.
            ok=ok&&s->LastFramePhaseCheck()==(((c.temporal==4&&c.edge>=5)||(c.temporal==3&&c.edge==5))&&k>=1);
            // Variant 6: the reprojected check in the other frames from frame 2 after the reset (frame t-2 exists).
            ok=ok&&s->LastFramePhaseMotionCheck()==(c.temporal==4&&(c.edge==6||c.edge==7||c.edge==9)&&k<1&&m_frame>=0&&(m_micro?m_frame:m_frame%240)>=2);
            // Object motion vectors: moving draws only in the -OV modes of the object scenes while the scooter moves
            // (phases 61..180; one frame of slack at each end for the order of the scene tick).
            const int moving=s->LastFrameMovingObjects(),ph=m_micro?m_frame:m_frame%240;
            if(!c.objVel||!m_object)ok=ok&&moving==0;
            else if(ph>=62&&ph<=180)ok=ok&&moving>0;
            else if(ph<=60||ph>=182)ok=ok&&moving==0;
            if(c.objVel&&m_object&&(ph==61||ph==62||ph==180||ph==181))tool.ReportAddRowValues({"moving_objects",c.name,std::to_string(m_frame),std::to_string(moving)});
        }
        if(color->GetSizeX()!=1920||color->GetSizeY()!=1061){ok=false;tool.ReportAddRowValues({"failed_size",c.name,std::to_string(m_frame),std::to_string(color->GetSizeX()),std::to_string(color->GetSizeY()),"FAIL"});}
        if(!ok)tool.ReportAddRowValues({"failed_state",c.name,std::to_string(m_frame),"FAIL"});
        m_failed=m_failed||!ok;
        if(m_frame<0||(m_showcase&&!Saved(m_frame)))return;
        tool.ReportAddRowValues({"mode_check",c.name,std::to_string(m_frame),s->LastFrameVelocitySkipped()?"velocity_skipped":"velocity_computed",
            s->LastFrameCameraJittered()?"jittered":"no_jitter",std::to_string(s->LastFrameStillVariant()),ok?"PASS":"FAIL"});
        const auto dir=m_output+vaStringTools::SimpleWiden(c.name)+L"/";vaFileTools::EnsureDirectoryExists(dir);
        if(!color->SaveToPNGFile(ctx,dir+vaStringTools::SimpleWiden(vaStringTools::Format("frame_%05d.png",m_frame))))m_failed=true;
        if(m_showcase)m_parent.SaveBackbufferAfterUI(dir+vaStringTools::SimpleWiden(vaStringTools::Format("screen_%05d.png",m_frame)));
    }
    bool IsDone(AutoBenchTool&) const override {return m_done;}
    float GetProgress() const override {return float(m_slot)/float(m_modes.size());}
};

// -improvedSmaaSmoke / -improvedSmaaBenchmark "<bistro|minecraft|bistro-object-cam> <output dir>": GPU time of the AA (profiler scope
// SMAA, velocity pass included) and of the whole frame on the capture timeline (fixed 60 Hz, still 60 / move 120 /
// still 60 frames from play time 2.0, history reset every 240 frames). Each measured frame's own GPU result is read by
// frame ID 6 frames later (x: metrics). After a 30 s precondition each mode renders 300 warm-up frames and 240 (Smoke,
// 1 run) or 4,800 (Benchmark, 6 runs, mode order reversed every other run) measured frames. No PNG; UI hidden.
class BenchItemImprovedSmaaTiming : public AutoBenchToolWorkItem {
    struct Mode {const char *name; CMAA2Sample::AAType aa; int temporal; bool noSkip=false; int edge=0; bool objVel=false; int impl=0; bool jitterOff=false;};
    std::vector<Mode> m_modes;
    bool m_minecraft,m_objectCam,m_started=false,m_done=false,m_failed=false,m_rendered=false;   // m_objectCam: bistro-object-cam (the scooter moves with the camera path)
    std::deque<std::pair<int64,int>> m_pending;   // measured frames not read yet: (frame ID, harness frame)
    int m_slot=0,m_frame=-300,m_run=0,m_measureFrames,m_repeats,m_width=-1,m_height=-1,m_fullscreen=-1;
    double m_until=0,m_lastProgress=0;
    std::map<std::string,std::vector<double>> m_samples;
    std::string m_only;
    bool m_stages=false;   // IMPROVED_SMAA_STAGES=1: also the per-pass scopes of vaSMAAWrapper::SetStageTimers
    const Mode& Current() const {return m_modes[m_run%2?m_modes.size()-1-m_slot:m_slot];}
    static bool MovingPhase(int phase) {return phase>=61&&phase<=180;}
    static const vaNestedProfilerNode* Node(const char *name) {auto p=vaProfiler::GetInstancePtr();return p?p->FindNode(name):nullptr;}
    static int64 CurrentFrameID() {auto n=Node("WholeFrame");return n&&n->GetGPUTimer()?n->GetGPUTimer()->GetCurrentFrameID():-1;}
    void Configure() {
        const auto& c=Current();auto s=m_parent.GetSMAA();
        s->CleanupTemporaryResources();
        s->GetSettings().Preset=vaSMAAWrapper::PRESET_ULTRA;
        s->GetSettings().TemporalEnabled=c.temporal>=0;
        if(c.temporal>=0)s->GetSettings().TemporalMethod=(vaSMAAWrapper::Temporal)c.temporal;
        s->SetFusedStillSkipDisabled(c.noSkip);s->SetFusedEdgeVariant(c.edge);s->SetFusedEdgeImpl(c.impl);s->SetObjectMotionVectors(c.objVel);s->SetTemporalPatternOff(c.jitterOff);s->SetStageTimers(m_stages);
        m_parent.Settings().CurrentAAOption=c.aa;
        s->ResetTemporalHistory();m_frame=-300;m_samples.clear();m_pending.clear();m_rendered=false;
        m_lastProgress=m_parent.GetApplication().GetTimeFromStart();
    }
    void DrainExact() {
        const int64 now=CurrentFrameID();
        while(!m_pending.empty()&&m_pending.front().first<=now-6) {
            const int64 id=m_pending.front().first;const int ph=m_pending.front().second%240;m_pending.pop_front();
            static const char *const kStages[]={"WholeFrame","SMAA","SMAAStageVelocity","SMAAStageObjectVelocity","SMAAStageEdges","SMAAStageWeights","SMAAStageNeighborhood","SMAAStageResolve"};
            for(int i=0;i<(m_stages?8:2);i++) {const char *name=kStages[i];
                const auto node=Node(name);double t=0;
                const bool found=node&&node->GetGPUTimer()&&node->GetGPUTimer()->GetFrameTime(id,t);
                if(!found||!std::isfinite(t)||t<0)m_failed=true;
                const std::string x=std::string("x:")+name;t*=1000.0;
                m_samples[x].push_back(t);m_samples[x+(MovingPhase(ph)?"/moving":"/still")].push_back(t);
            }
        }
    }
    void Summarize(AutoBenchTool& tool,const std::string& metric,std::vector<double> v) {
        const size_t expected=metric.find('/')==std::string::npos?size_t(m_measureFrames):size_t(m_measureFrames/2);
        if(v.size()!=expected){m_failed=true;tool.ReportAddRowValues({"failed_samples",Current().name,metric,std::to_string(v.size()),"FAIL"});return;}
        double mean=0;for(double x:v)mean+=x;mean/=v.size();std::sort(v.begin(),v.end());
        double variance=0;for(double x:v)variance+=(x-mean)*(x-mean);variance/=v.size();
        tool.ReportAddRowValues({"timing",Current().name,std::to_string(m_run),metric,std::to_string(v.size()),vaStringTools::Format("%.9f",mean),
            vaStringTools::Format("%.9f",v[(v.size()-1)/2]),vaStringTools::Format("%.9f",v[size_t((v.size()-1)*.95)]),vaStringTools::Format("%.9f",v[size_t((v.size()-1)*.99)]),
            vaStringTools::Format("%.9f",sqrt(variance))});
    }
    void Finish(AutoBenchTool& tool) {
        tool.ReportAddText(m_failed?"Aggregate: FAIL\r\n":"Aggregate: PASS\r\n");tool.ReportFinish();
        m_done=true;const_cast<vaApplicationBase&>(m_parent.GetApplication()).Quit();
    }
public:
    BenchItemImprovedSmaaTiming(CMAA2Sample& parent,bool benchmark,bool minecraft,bool objectCam=false):AutoBenchToolWorkItem(parent),m_minecraft(minecraft),m_objectCam(objectCam),
        m_measureFrames(benchmark?4800:240),m_repeats(benchmark?6:1) {
        using AA=CMAA2Sample::AAType;
        // case 4 (SMAA + T2x-R), the shipped Improved, T2x-R Fast, its parts (fused resolve alone) and T2x-R with Adaptive.
        m_modes={{"O-T2X-R",AA::SMAA,1},{"O-FR-NS",AA::SMAA,3,true},{"O-FR",AA::SMAA,3},{"A-T2X-R",AA::SMAA_Adaptive,1},{"A-FR",AA::SMAA_Adaptive,3},{"A-SEL",AA::SMAA_Adaptive,2},
                 {"O-ER",AA::SMAA,4},{"A-ER",AA::SMAA_Adaptive,4},{"O-ER3",AA::SMAA,4,false,1},{"A-ER3",AA::SMAA_Adaptive,4,false,1},{"O-ERD",AA::SMAA,4,false,2},{"A-ERD",AA::SMAA_Adaptive,4,false,2},{"O-ERD5",AA::SMAA,4,false,3},{"A-ERD5",AA::SMAA_Adaptive,4,false,3},{"O-ERDB",AA::SMAA,4,false,4},{"A-ERDB",AA::SMAA_Adaptive,4,false,4},{"O-ERSP",AA::SMAA,4,false,5},{"A-ERSP",AA::SMAA_Adaptive,4,false,5},{"O-ERSM",AA::SMAA,4,false,6},{"A-ERSM",AA::SMAA_Adaptive,4,false,6},{"O-ERSW",AA::SMAA,4,false,7},{"A-ERSW",AA::SMAA_Adaptive,4,false,7},{"O-ERSH",AA::SMAA,4,false,8},{"A-ERSH",AA::SMAA_Adaptive,4,false,8},{"O-ERSC",AA::SMAA,4,false,9},{"A-ERSC",AA::SMAA_Adaptive,4,false,9},
                 {"O-T2X-OV",AA::SMAA,1,false,0,true},{"A-T2X-OV",AA::SMAA_Adaptive,1,false,0,true},{"O-ERSP-OV",AA::SMAA,4,false,5,true},{"A-ERSP-OV",AA::SMAA_Adaptive,4,false,5,true},{"O-ERSC-OV",AA::SMAA,4,false,9,true},{"A-ERSC-OV",AA::SMAA_Adaptive,4,false,9,true},{"O-ERSP-OV-AC",AA::SMAA,4,false,10,true},{"A-ERSP-OV-AC",AA::SMAA_Adaptive,4,false,10,true},{"O-ERSP-OV-A8",AA::SMAA,4,false,11,true},{"A-ERSP-OV-A8",AA::SMAA_Adaptive,4,false,11,true},
                 {"O-ERSP-OV-AV",AA::SMAA,4,false,13,true},{"A-ERSP-OV-AV",AA::SMAA_Adaptive,4,false,13,true},{"O-ERSP-OV-AB",AA::SMAA,4,false,14,true},{"A-ERSP-OV-AB",AA::SMAA_Adaptive,4,false,14,true},
                 {"O-ERSP-OV-AVR",AA::SMAA,4,false,15,true},{"A-ERSP-OV-AVR",AA::SMAA_Adaptive,4,false,15,true},{"O-ERSP-OV-ABR",AA::SMAA,4,false,16,true},{"A-ERSP-OV-ABR",AA::SMAA_Adaptive,4,false,16,true},
                 {"O-ERSP-OV-AVL",AA::SMAA,4,false,18,true},{"A-ERSP-OV-AVL",AA::SMAA_Adaptive,4,false,18,true},{"O-ERSP-OV-AVLG16",AA::SMAA,4,false,19,true},{"A-ERSP-OV-AVLG16",AA::SMAA_Adaptive,4,false,19,true},
                 {"O-ERSP-OV-AVLG32",AA::SMAA,4,false,20,true},{"A-ERSP-OV-AVLG32",AA::SMAA_Adaptive,4,false,20,true},
                 {"O-ERSP-OV-AVLG64",AA::SMAA,4,false,21,true},{"A-ERSP-OV-AVLG64",AA::SMAA_Adaptive,4,false,21,true},{"O-ERSP-OV-RJ32",AA::SMAA,4,false,22,true},{"A-ERSP-OV-RJ32",AA::SMAA_Adaptive,4,false,22,true},
                 {"O-ERSP-OV-AVLG32C4",AA::SMAA,4,false,23,true},{"A-ERSP-OV-AVLG32C4",AA::SMAA_Adaptive,4,false,23,true},{"O-ERSP-OV-AVLG32T4",AA::SMAA,4,false,24,true},{"A-ERSP-OV-AVLG32T4",AA::SMAA_Adaptive,4,false,24,true},
                 {"O-ERSP-OV-AVLG32T8",AA::SMAA,4,false,25,true},{"A-ERSP-OV-AVLG32T8",AA::SMAA_Adaptive,4,false,25,true},
                 {"O-ERSP-OV-AVLG32W8",AA::SMAA,4,false,26,true},{"A-ERSP-OV-AVLG32W8",AA::SMAA_Adaptive,4,false,26,true},
                 {"O-ERSP-OV-AVLG32F8",AA::SMAA,4,false,27,true},{"A-ERSP-OV-AVLG32F8",AA::SMAA_Adaptive,4,false,27,true},
                 {"O-ERSP-OV-AVLG32S8",AA::SMAA,4,false,28,true},{"A-ERSP-OV-AVLG32S8",AA::SMAA_Adaptive,4,false,28,true},{"O-ERSP-OV-AVLG32L8",AA::SMAA,4,false,29,true},{"A-ERSP-OV-AVLG32L8",AA::SMAA_Adaptive,4,false,29,true},
                 {"O-ERSP-OV-AVLG32RD",AA::SMAA,4,false,30,true},{"A-ERSP-OV-AVLG32RD",AA::SMAA_Adaptive,4,false,30,true},{"O-ERSP-OV-AVLG32TF",AA::SMAA,4,false,31,true},{"A-ERSP-OV-AVLG32TF",AA::SMAA_Adaptive,4,false,31,true},
                 // ERSP selection cost (experiment/edge-t2xr-selection-cost): G, O, GO select the same pixels as ERSP; NP and SO are diagnostics
                 {"O-ERSP-G",AA::SMAA,4,false,5,false,1},{"A-ERSP-G",AA::SMAA_Adaptive,4,false,5,false,1},{"O-ERSP-O",AA::SMAA,4,false,5,false,2},{"A-ERSP-O",AA::SMAA_Adaptive,4,false,5,false,2},
                 {"O-ERSP-GO",AA::SMAA,4,false,5,false,3},{"A-ERSP-GO",AA::SMAA_Adaptive,4,false,5,false,3},{"O-ERSP-NP",AA::SMAA,4,false,5,false,4},{"O-ERSP-SO",AA::SMAA,4,false,5,false,5},
                 {"O-ERSP-50",AA::SMAA,4,false,5,false,6},{"A-ERSP-50",AA::SMAA_Adaptive,4,false,5,false,6},
                 // Fewer reads (experiment/ersp-fewer-reads)
                 {"O-FR-VD",AA::SMAA,3,false,0,false,7},{"O-ERSP-VD",AA::SMAA,4,false,5,false,7},{"O-ERSP-BW",AA::SMAA,4,false,5,false,8},
                 {"O-ERSP-PH",AA::SMAA,4,false,5,false,9},{"O-ERSP-VDPH",AA::SMAA,4,false,5,false,10},{"O-ERSP-ALL",AA::SMAA,4,false,5,false,11},
                 // experiment/aersp-ov-ph
                 {"O-ERSP-OV-PH",AA::SMAA,4,false,5,true,9},{"A-ERSP-OV-PH",AA::SMAA_Adaptive,4,false,5,true,9},
                 // experiment/aersp-ov-ph-jitter-off
                 {"O-T2X-R-JO",AA::SMAA,1,false,0,false,0,true},{"A-T2X-R-JO",AA::SMAA_Adaptive,1,false,0,false,0,true},
                 {"O-ERSP-OV-PH-JO",AA::SMAA,4,false,5,true,9,true},{"A-ERSP-OV-PH-JO",AA::SMAA_Adaptive,4,false,5,true,9,true},
                 // experiment/aersp-ov-ph-ablation
                 {"A-ERDB-OV-PH",AA::SMAA_Adaptive,4,false,4,true,9},{"A-ERDB-OV",AA::SMAA_Adaptive,4,false,4,true},
                 {"A-ERSP-PH",AA::SMAA_Adaptive,4,false,5,false,9},{"A-ERSP-OV-NP",AA::SMAA_Adaptive,4,false,5,true,4},
                 // experiment/aersp-ov-fr-comparison
                 {"A-FR-OV",AA::SMAA_Adaptive,3,false,0,true},{"A-FR-SP-OV",AA::SMAA_Adaptive,3,false,5,true},
                 // experiment/afr-ov-ablation
                 {"A-FR-OV-NS",AA::SMAA_Adaptive,3,true,0,true}};
        // IMPROVED_SMAA_ONLY=<name,name,...>: only these modes (short trials; the report records the list).
        char only[512]={};
        char stages[8]={};m_stages=GetEnvironmentVariableA("IMPROVED_SMAA_STAGES",stages,sizeof(stages))>0&&stages[0]=='1';
        if(GetEnvironmentVariableA("IMPROVED_SMAA_ONLY",only,sizeof(only))>0) {
            const std::string list=std::string(",")+only+",";std::vector<Mode> kept;
            for(const auto& m:m_modes)if(list.find(std::string(",")+m.name+",")!=std::string::npos)kept.push_back(m);
            m_modes=kept;m_only=only;
        }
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
            tool.ReportAddText(std::string("Final SMAA demo timing (")+(m_repeats>1?"benchmark":"smoke")+"). Scene: "+(m_minecraft?"minecraft":m_objectCam?"bistro-object-cam (the scooter moves in phases 61..180)":"bistro")+"\r\n");
            tool.ReportAddText(vaStringTools::Format("fixed60; still60/move120/still60 from play time 2.0; history reset every 240 frames; 30 s precondition; 300 warm-up; %d frames x %d runs; Ultra; no PNG; UI hidden.\r\n",m_measureFrames,m_repeats));
            tool.ReportAddText("x: metrics: each measured frame's own GPU result by frame ID, read 6 frames later.\r\n");
            if(!m_only.empty())tool.ReportAddText("Modes limited by IMPROVED_SMAA_ONLY: "+m_only+"\r\n");
            if(m_stages)tool.ReportAddText("IMPROVED_SMAA_STAGES: per-pass scopes inside SMAA (diagnostic; the scopes add timestamp queries to the SMAA time).\r\n");
            tool.ReportAddText("timing columns: type,mode,run,metric,samples,mean_ms,median_ms,p95_ms,p99_ms,stddev_ms\r\n");
            Configure();m_until=now+30;
        }else if(m_until!=0) {
            if(now<m_until){m_parent.GetFlythroughCameraController()->SetPlayTime(2);if(m_objectCam)m_parent.SetBistroMovingObject(kBistroObjectBox,BistroObjectOffset(0),nullptr);return;}
            m_until=0;Configure();
        }else {
            if(!m_rendered){if(now-m_lastProgress>90){m_failed=true;tool.ReportAddText("Render-readiness timeout.\r\n");Finish(tool);}return;}
            m_rendered=false;m_lastProgress=now;
            DrainExact();
            ++m_frame;
            // After the measured frames the run renders on (not sampled) until their exact results are read.
            if(m_frame>=m_measureFrames&&!m_pending.empty()) {
                if(m_frame>m_measureFrames+30){m_failed=true;tool.ReportAddText("Exact GPU results not read 30 frames after the run.\r\n");Finish(tool);return;}
            }else if(m_frame>=m_measureFrames) {
                for(auto& kv:m_samples)Summarize(tool,kv.first,kv.second);
                if(m_samples.size()!=(m_stages?24u:6u)){m_failed=true;tool.ReportAddRowValues({"failed_metrics",Current().name,std::to_string(m_samples.size()),"FAIL"});}
                if(++m_slot==int(m_modes.size())){m_slot=0;++m_run;}
                if(m_run==m_repeats){Finish(tool);return;}
                Configure();
            }
        }
        const int phase=m_frame<0?0:m_frame%240;
        if(m_frame>=0&&phase==0)m_parent.GetSMAA()->ResetTemporalHistory();
        m_parent.GetFlythroughCameraController()->SetPlayTime(2.0f+float(vaMath::Clamp(phase-60,0,120))/60.0f);
        // The first tick falls through here before the 30 s wait, while the scene is still loading: only a failure after the wait counts.
        if(m_objectCam&&!m_parent.SetBistroMovingObject(kBistroObjectBox,BistroObjectOffset(phase),nullptr)&&m_until==0){m_failed=true;tool.ReportAddText("Moving object setup failed.\r\n");Finish(tool);}
    }
    void OnRender(AutoBenchTool&) override {}
    void OnRenderComparePoint(AutoBenchTool& tool,vaImageCompareTool&,vaRenderDeviceContext&,const shared_ptr<vaTexture>& color,shared_ptr<vaPostProcess>&) override {
        if(m_done||m_until!=0)return;m_rendered=true;const auto s=m_parent.GetSMAA();const auto& c=Current();
        if(m_frame>=0&&m_frame<m_measureFrames)m_pending.push_back({CurrentFrameID(),m_frame});
        const bool skips=c.temporal==2||((c.temporal==3||c.temporal==4)&&!c.noSkip);
        bool ok=m_parent.Settings().CurrentAAOption==c.aa&&s->GetSettings().Preset==vaSMAAWrapper::PRESET_ULTRA&&s->GetAdaptiveSearch()==(c.aa==CMAA2Sample::AAType::SMAA_Adaptive)
            &&s->GetTemporalActive()&&((s->GetPresentedOutputOverride()!=nullptr)==(c.temporal==2));
        if(m_frame>=0) {
            const int ph=m_frame%240;const bool same=ph!=0&&!MovingPhase(ph);
            ok=ok&&s->LastFrameVelocitySkipped()==(skips&&same)&&(c.temporal==2||s->LastFrameCameraJittered()!=c.jitterOff);
            const bool sameBefore=ph>=2&&!MovingPhase(ph-1);
            ok=ok&&s->LastFramePhaseCheck()==(((c.temporal==4&&c.edge>=5)||(c.temporal==3&&c.edge==5))&&same&&sameBefore);
            ok=ok&&s->LastFramePhaseMotionCheck()==(c.temporal==4&&(c.edge==6||c.edge==7||c.edge==9)&&ph>=2&&!(same&&sameBefore));
            const int moving=s->LastFrameMovingObjects();
            if(!c.objVel||!m_objectCam)ok=ok&&moving==0;
            else if(ph>=62&&ph<=180)ok=ok&&moving>0;
            else if(ph<=60||ph>=182)ok=ok&&moving==0;
        }
        if(m_width<0){m_width=int(color->GetSizeX());m_height=int(color->GetSizeY());}
        const int fullscreen=int(m_parent.GetApplication().GetFullscreenState());
        if(m_fullscreen<0)m_fullscreen=fullscreen;
        if(fullscreen!=m_fullscreen||int(color->GetSizeX())!=m_width||int(color->GetSizeY())!=m_height){ok=false;tool.ReportAddRowValues({"failed_window",c.name,std::to_string(m_frame),"FAIL"});}
        if(!ok)tool.ReportAddRowValues({"failed_state",c.name,std::to_string(m_frame),"FAIL"});
        m_failed=m_failed||!ok;
    }
    bool IsDone(AutoBenchTool&) const override {return m_done;}
    float GetProgress() const override {return float(m_run*m_modes.size()+m_slot)/float(m_repeats*m_modes.size());}
};

static void QueueImprovedSmaaValidation(CMAA2Sample& parent,AutoBenchTool& tool) {
    for(const auto& p:parent.GetApplication().GetCommandLineParameters()) {
        const bool capture=_wcsicmp(p.first.c_str(),L"improvedSmaaCapture")==0,showcase=_wcsicmp(p.first.c_str(),L"improvedSmaaShowcase")==0;
        const bool s2x=_wcsicmp(p.first.c_str(),L"improvedSmaaS2x")==0,micro=_wcsicmp(p.first.c_str(),L"improvedSmaaMicro")==0;
        const bool smoke=_wcsicmp(p.first.c_str(),L"improvedSmaaSmoke")==0,benchmark=_wcsicmp(p.first.c_str(),L"improvedSmaaBenchmark")==0;
        if(!capture&&!showcase&&!s2x&&!micro&&!smoke&&!benchmark)continue;
        std::wistringstream input(p.second);std::wstring scene,output;input>>scene>>output;
        if((smoke||benchmark)&&(scene==L"bistro"||scene==L"minecraft"||scene==L"bistro-object-cam")){tool.AddTask(std::make_shared<BenchItemImprovedSmaaTiming>(parent,benchmark,scene==L"minecraft",scene==L"bistro-object-cam"));return;}
        const bool objectCam=scene==L"bistro-object-cam",object=scene==L"bistro-object"||objectCam;
        if(object&&!capture){VA_LOG_ERROR("bistro-object is for -improvedSmaaCapture only (bistro-object-cam also for the timing)");return;}
        if((scene!=L"bistro"&&scene!=L"minecraft"&&!object)||output.empty()){VA_LOG_ERROR("Expected scene and output path without spaces");return;}
        tool.AddTask(std::make_shared<BenchItemImprovedSmaaValidation>(parent,showcase,scene==L"minecraft",output,s2x,micro,object&&!objectCam,objectCam));return;
    }
}

// -improvedSmaaScreens "<bistro|minecraft> <output dir>": without AutoBench, so the UI shows the normal AA option
// list. At startup it selects SMAA Adaptive with Temporal on, Selected + Cross5, at Ultra and turns on
// Play animation, then saves the displayed back buffer (with the UI) after 300, 330 and 360 completely drawn
// frames. After 400 frames it turns Play animation off, so the camera stops as it does in normal use (free-flight
// controller, auto exposure adapting, real frame times). It saves frames 520..523 and 6000..6003 (still_NNNN.png;
// the second set is several seconds after the stop, when auto exposure has adapted) and writes each one's
// still-phase state to still_state.txt. Then it changes the Temporal setting five times (see below) and quits
// after 6240.
void CMAA2Sample::ImprovedSmaaScreensTick(bool lastFrameComplete) {
    static int state=-1,completeFrames=0;static std::wstring dir;
    if(state==-1) {
        state=-2;ImprovedSmaaInstallAbortStack();
        for(const auto& p:GetApplication().GetCommandLineParameters()) {
            if(_wcsicmp(p.first.c_str(),L"improvedSmaaScreens")!=0)continue;
            std::wistringstream input(p.second);std::wstring scene;input>>scene>>dir;
            if((scene!=L"bistro"&&scene!=L"minecraft")||dir.empty()){VA_LOG_ERROR("Expected scene and output path without spaces");break;}
            m_settings.SceneChoice=scene==L"minecraft"?SceneSelectionType::MinecraftLostEmpire:SceneSelectionType::LumberyardBistro;
            m_settings.CurrentAAOption=AAType::SMAA_Adaptive;
            m_SMAA->GetSettings().Preset=vaSMAAWrapper::PRESET_ULTRA;
            m_SMAA->GetSettings().TemporalEnabled=true;m_SMAA->GetSettings().TemporalMethod=vaSMAAWrapper::Temporal::Selected;
            m_flythroughPlay=true;vaUIManager::GetInstance().SetVisible(true);
            vaFileTools::EnsureDirectoryExists(dir+L"/");state=0;
        }
    }
    if(state<0||!lastFrameComplete)return;
    ++completeFrames;
    if(completeFrames==300||completeFrames==330||completeFrames==360)
        SaveBackbufferAfterUI(dir+L"/"+vaStringTools::SimpleWiden(vaStringTools::Format("screen_%03d.png",completeFrames)));
    if(completeFrames==400)m_flythroughPlay=false;
    const bool stillSaved=(completeFrames>=520&&completeFrames<=523)||(completeFrames>=6000&&completeFrames<=6003);
    if((completeFrames>=521&&completeFrames<=524)||(completeFrames>=6001&&completeFrames<=6004)) {
        // The state of the frame drawn in the previous tick (the one saved as still_<completeFrames-1>).
        FILE *log=nullptr;
        if(_wfopen_s(&log,(dir+L"/still_state.txt").c_str(),L"a")==0&&log!=nullptr) {
            fprintf(log,"frame %d: %s, %s, variant %d\n",completeFrames-1,m_SMAA->LastFrameVelocitySkipped()?"velocity_skipped":"velocity_computed",
                m_SMAA->LastFrameCameraJittered()?"jittered":"no_jitter",m_SMAA->LastFrameStillVariant());
            fclose(log);
        }
    }
    if(stillSaved)
        SaveBackbufferAfterUI(dir+L"/"+vaStringTools::SimpleWiden(vaStringTools::Format("still_%04d.png",completeFrames)));
    // From 6010 the Temporal setting is changed while the demo runs, as the panel or the T and R keys do:
    // T2x, T2x Reprojected, off, then SMAA with Selected + Cross5 (camera still), then SMAA with T2x Reprojected
    // while the camera moves. 30 frames after each change the screen and the state of the last Draw() are saved.
    auto& ts=m_SMAA->GetSettings();
    if(completeFrames==6010)ts.TemporalMethod=vaSMAAWrapper::Temporal::T2x;
    if(completeFrames==6050)ts.TemporalMethod=vaSMAAWrapper::Temporal::T2xReprojected;
    if(completeFrames==6090)ts.TemporalEnabled=false;
    if(completeFrames==6130){m_settings.CurrentAAOption=AAType::SMAA;ts.TemporalEnabled=true;ts.TemporalMethod=vaSMAAWrapper::Temporal::Selected;}
    if(completeFrames==6170){ts.TemporalMethod=vaSMAAWrapper::Temporal::T2xReprojected;m_flythroughPlay=true;}
    static const struct{int frame;const char *name;} switches[]={{6040,"a_t2x"},{6080,"a_t2x_r"},{6120,"a_off"},{6160,"o_selected_still"},{6230,"o_t2x_r_moving"}};
    for(const auto& s:switches) {
        if(completeFrames!=s.frame)continue;
        FILE *log=nullptr;
        if(_wfopen_s(&log,(dir+L"/switch_state.txt").c_str(),L"a")==0&&log!=nullptr) {
            fprintf(log,"%s: adaptive %d, temporal %d, jittered %d, velocity_skipped %d, variant %d, presented_history %d\n",s.name,m_SMAA->GetAdaptiveSearch()?1:0,
                m_SMAA->GetTemporalActive()?1:0,m_SMAA->LastFrameCameraJittered()?1:0,m_SMAA->LastFrameVelocitySkipped()?1:0,m_SMAA->LastFrameStillVariant(),
                m_SMAA->GetPresentedOutputOverride()!=nullptr?1:0);
            fclose(log);
        }
        SaveBackbufferAfterUI(dir+L"/switch_"+vaStringTools::SimpleWiden(s.name)+L".png");
    }
    if(completeFrames==6240)const_cast<vaApplicationBase&>(GetApplication()).Quit();
}
