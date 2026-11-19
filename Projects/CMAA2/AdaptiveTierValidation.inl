#include <fstream>
#include <sstream>

// Adaptive tier validation (experiment/adaptive-tier-validation): SMAA 1X (no jitter, no history)
// with Original and Adaptive search on the same 240-frame timeline as the selected-temporal
// harness (still 60, move 120, still 60 from play time 2.0). Spatial only, so the tier effect is
// not mixed with temporal accumulation.
//   Capture:    RGB PNG of every frame for every mode.
//   Diagnostic: Capture plus a staging readback of the edge, tier, weight and input-luma targets
//               on every 10th frame (research only, never timed).
//   Sample:     dense-sweep screening: PNG and per-pixel search-iteration count (diagnostic counter
//               shader) on every 10th frame only; weights for the first three modes (anchors),
//               edges/meta/luma for the first mode.
//   Smoke/Benchmark: GPU timing with PNG and readback Off. Profile adds SP_Edge/SP_Weights/SP_Blend.
// Mode sets: core (format and NoReduce controls), sweep (one tier value changed at a time), all,
// or file:<path> with one mode per line: name adaptive T1 T2 S0 D0 S1 D1 MaxSteps MaxDiag EdgeFormat
// [Preset [TierRule [MetaClear [MetaProbe [EdgeThreshold [BinLo BinHi]]]]]] (MaxSteps/MaxDiag -1 = preset; >= 0 = uniform Original search or
// the top Adaptive tier; Preset 0 Low, 1 Medium, 2 High, 3 Ultra (default); TierRule 0 fixed S0..D1
// (default), 1 preset-relative lower tiers: 1/4 and 1/2 of the preset steps, S0..D1 ignored;
// MetaClear 0 (default) skips the per-frame clear of the Adaptive tier target, 1 clears it as before
// 2026-11-17; Diagnostic and Sample always clear because they dump the whole target; MetaProbe 0
// normal, 1 tier written but not read, 2 no tier target: SMAAAdaptiveTierConfig::metaProbe, Adaptive
// timing/capture only). EdgeFormat 0 default, 1 RG8, 2 RGBA8, 3 B5G6R5 edges with the tier in the third
// channel and no R8 tier target (SMAAEdgeFormat::B5G6R5Tier; Adaptive, MetaProbe 0, timing/capture only),
// 4 the same with RGBA8 edges (SMAAEdgeFormat::RGBA8Tier). EdgeThreshold (luma, 0..1; -1 default = preset)
// replaces the preset's edge detection threshold for Adaptive modes (SMAAAdaptiveTierConfig::threshold);
// BinLo BinHi (luma levels) limit it to pixels whose finalDelta lies in that bin.
class BenchItemAdaptiveTierValidation : public AutoBenchToolWorkItem {
public:
    enum class Phase {Capture, Diagnostic, Smoke, Benchmark, Profile, Sample};
private:
    using Research=vaSMAAWrapper::AdaptiveResearch;
    struct Mode {std::string name; bool adaptive; Research research; int preset=vaSMAAWrapper::PRESET_ULTRA;};
    std::vector<Mode> m_modes;
    Phase m_phase;
    bool m_minecraft,m_started=false,m_done=false,m_failed=false,m_rendered=false;
    int m_slot=0,m_frame=-60,m_run=0,m_measureFrames,m_repeats;
    double m_until=0,m_lastProgress=0;
    std::wstring m_output;
    std::string m_set;
    std::map<std::string,std::vector<double>> m_samples;
    std::map<std::string,int> m_reportedFormat;
    bool Capturing() const {return m_phase==Phase::Capture||m_phase==Phase::Diagnostic||m_phase==Phase::Sample;}
    const Mode& Current() const {return m_modes[m_run%2?m_modes.size()-1-m_slot:m_slot];}
    void Configure() {
        const auto& c=Current();auto s=m_parent.GetSMAA();
        s->CleanupTemporaryResources();
        m_parent.Settings().CurrentAAOption=CMAA2Sample::AAType::SMAA;
        Research r=c.research;r.CountSearch=m_phase==Phase::Sample;
        s->GetSettings().Preset=(vaSMAAWrapper::Preset)c.preset;
        s->ApplySpatialOnly(c.adaptive);s->SetAdaptiveResearch(r);s->SetPassTimersEnabled(m_phase==Phase::Profile);
        m_frame=Capturing()?-60:-300;m_samples.clear();m_rendered=false;
        m_lastProgress=m_parent.GetApplication().GetTimeFromStart();
    }
    static double Time(const char *name) {
        auto p=vaProfiler::GetInstancePtr();auto n=p?p->FindNode(name):nullptr;
        return n?n->GetFrameLastTotalTimeGPU()*1000.0:0;
    }
    void Summarize(AutoBenchTool& tool,const std::string& metric,std::vector<double> v) {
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
    void Add(const std::string& name,bool adaptive,Research r=Research()) {m_modes.push_back({name,adaptive,r});}
    // Diagnostic and Sample dump the whole tier target, which is only valid when it is cleared.
    void ClearMetaForDumps() {
        if(m_phase==Phase::Diagnostic||m_phase==Phase::Sample)for(auto& m:m_modes)m.research.ClearMeta=true;
    }
    static std::string Describe(const Mode& m) {
        const auto& r=m.research;
        return vaStringTools::Format("%s,%d,%.9g,%.9g,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.9g,%d,%d",m.name.c_str(),m.adaptive?1:0,r.T1,r.T2,r.Steps0,r.Diag0,r.Steps1,r.Diag1,r.MaxSteps,r.MaxDiag,r.EdgeFormat,m.preset,r.TierRule,r.ClearMeta?1:0,r.MetaProbe,r.EdgeThreshold,r.ThresholdBinLo,r.ThresholdBinHi);
    }
public:
    BenchItemAdaptiveTierValidation(CMAA2Sample& parent,Phase phase,bool minecraft,std::wstring output,std::string set):
        AutoBenchToolWorkItem(parent),m_phase(phase),m_minecraft(minecraft),
        m_measureFrames(phase==Phase::Smoke?240:4800),m_repeats(phase==Phase::Smoke?1:6),m_output(output),m_set(set) {
        if(set.rfind("file:",0)==0) {
            std::ifstream in(set.substr(5));std::string line;
            while(std::getline(in,line)) {
                if(!line.empty()&&line.back()=='\r')line.pop_back();
                if(line.empty()||line[0]=='#')continue;
                std::istringstream l(line);Mode m;int adaptive=0;
                if(l>>m.name>>adaptive>>m.research.T1>>m.research.T2>>m.research.Steps0>>m.research.Diag0>>m.research.Steps1>>m.research.Diag1
                    >>m.research.MaxSteps>>m.research.MaxDiag>>m.research.EdgeFormat){
                    m.adaptive=adaptive!=0;std::string extra;
                    int metaClear=0,metaProbe=0,binLo=-1,binHi=-1;float edgeThreshold=-1.0f;bool metaClearGiven=false;
                    if(l>>extra){m.preset=std::atoi(extra.c_str());if(l>>extra){m.research.TierRule=std::atoi(extra.c_str());if(l>>extra){metaClear=std::atoi(extra.c_str());metaClearGiven=true;
                        if(l>>extra){metaProbe=std::atoi(extra.c_str());if(l>>extra){edgeThreshold=float(std::atof(extra.c_str()));if(l>>extra){binLo=std::atoi(extra.c_str());if(l>>extra)binHi=std::atoi(extra.c_str());}}}}}}
                    m.research.ClearMeta=metaClear!=0;m.research.MetaProbe=metaProbe;m.research.EdgeThreshold=edgeThreshold<0?-1.0f:edgeThreshold;m.research.ThresholdBinLo=binLo;m.research.ThresholdBinHi=binHi;
                    // An explicit MetaClear 0 is refused for Diagnostic and Sample, whose full meta dumps
                    // need the clear (ClearMetaForDumps turns it on for the default).
                    if(m.preset<vaSMAAWrapper::PRESET_LOW||m.preset>vaSMAAWrapper::PRESET_ULTRA||m.research.TierRule<0||m.research.TierRule>1
                        ||(m.research.TierRule!=0&&!m.adaptive)||metaClear<0||metaClear>1||(metaClearGiven&&!metaClear&&(m_phase==Phase::Diagnostic||m_phase==Phase::Sample))
                        ||metaProbe<0||metaProbe>2||(metaProbe&&(!m.adaptive||m_phase==Phase::Diagnostic||m_phase==Phase::Sample))
                        ||m.research.EdgeFormat<0||m.research.EdgeFormat>4||edgeThreshold>1.0f||(edgeThreshold>=0&&!m.adaptive)||(binLo>=0&&(edgeThreshold<0||binHi<binLo||binHi>255))||(binLo<0&&binHi>=0)
                        ||(m.research.EdgeFormat>=3&&(!m.adaptive||metaProbe||m_phase==Phase::Diagnostic||m_phase==Phase::Sample))
                        ||(l>>extra)){m_modes.clear();return;}
                    m_modes.push_back(m);
                }
                else {m_modes.clear();return;}
            }
            ClearMetaForDumps();
            return;
        }
        const bool core=set=="core"||set=="all",sweep=set=="sweep"||set=="all";
        if(core||sweep){Add("O-1X",false);Add("A-1X",true);}
        if(core) {
            Research r;r.T1=0.f;r.T2=0.f;Add("A-1X-NoReduce",true,r);          // tier target and read kept, every edge Ultra
            r=Research();r.EdgeFormat=2;Add("O-1X-RGBA8",false,r);Add("A-1X-RGBA8",true,r);
            r=Research();r.EdgeFormat=1;Add("O-1X-RG8",false,r);
        }
        if(sweep) {
            for(float t:{0.05f,0.075f,0.15f,0.2f}){Research r;r.T1=t;Add(vaStringTools::Format("A-1X-T1_%g",t),true,r);}
            for(float t:{0.2f,0.25f,0.5f,1.01f}){Research r;r.T2=t;Add(vaStringTools::Format("A-1X-T2_%g",t),true,r);}
            for(int n:{2,8}){Research r;r.Steps0=n;Add(vaStringTools::Format("A-1X-S0_%d",n),true,r);}
            for(int n:{4,16}){Research r;r.Steps1=n;Add(vaStringTools::Format("A-1X-S1_%d",n),true,r);}
        }
        ClearMetaForDumps();
    }
    bool Valid() const {return !m_modes.empty();}
    void Tick(AutoBenchTool& tool,float) override {
        const double now=m_parent.GetApplication().GetTimeFromStart();
        if(!m_started) {
            m_started=true;m_parent.GetSMAA()->GetSettings().Preset=(vaSMAAWrapper::Preset)m_modes[0].preset;
            m_parent.Settings().SceneChoice=m_minecraft?CMAA2Sample::SceneSelectionType::MinecraftLostEmpire:CMAA2Sample::SceneSelectionType::LumberyardBistro;
            m_parent.SetRequireDeterminism(true);m_parent.SetFixedDeltaTime(1.0f/60.0f);
            m_parent.PostProcessTonemap()->Settings().AutoExposureAdaptationSpeed=std::numeric_limits<float>::infinity();
            vaUIManager::GetInstance().SetVisible(false);vaUIManager::GetInstance().SetConsoleVisible(false);
            auto& app=const_cast<vaApplicationBase&>(m_parent.GetApplication());app.SetVsync(false);app.SetFramerateLimit(0);
            tool.ReportStart();
            tool.ReportAddText("Adaptive tier validation: SMAA 1X (no jitter, no history), Original and Adaptive search.\r\n");
            tool.ReportAddText(std::string("Scene: ")+(m_minecraft?"minecraft":"bistro")+"\r\nPreset per mode (default Ultra); fixed60; still60/move120/still60 from play time 2.0; mode set "+m_set+"\r\n");
            static const char *phases[]={"Capture: RGB PNG every frame, 60 warmup.\r\n",
                "Diagnostic: RGB PNG every frame, staging readback of edges/meta/weights/luma every 10th frame, 60 warmup.\r\n",
                "Smoke: PNG/readback Off; 30s precondition; 300 warmup; 240 frames x 1.\r\n",
                "Benchmark: PNG/readback Off; 30s precondition; 300 warmup; 4800 frames x 6 alternating repeats.\r\n",
                "Profile: as Benchmark plus GPU pass timers SP_Edge/SP_Weights/SP_Blend.\r\n",
                "Sample: diagnostic search-iteration counter shader; PNG and count on every 10th frame, weights for the first three modes, edges/meta/luma for the first mode; 60 warmup.\r\n"};
            tool.ReportAddText(phases[int(m_phase)]);
            tool.ReportAddText("mode columns: mode,name,adaptive,T1,T2,Steps0,Diag0,Steps1,Diag1(-1=half of max),MaxSteps,MaxDiag(-1=preset),EdgeFormat(0 default,1 RG8,2 RGBA8,3 B5G6R5 with the tier in B,4 RGBA8 with the tier in B; Adaptive only),Preset(0 Low..3 Ultra),TierRule(0 fixed,1 preset-relative),MetaClear(0 default no per-frame tier-target clear,1 cleared; Adaptive only),MetaProbe(0 normal,1 tier written not read,2 no tier target),EdgeThreshold(-1 preset; Adaptive only),BinLo,BinHi(finalDelta luma levels of the raised threshold; -1 all)\r\n");
            for(const auto& m:m_modes)tool.ReportAddRowValues({"mode",Describe(m)});
            tool.ReportAddText("timing columns: type,mode,run,metric,samples,mean_ms,median_ms,p95_ms,p99_ms,stddev_ms,slowest_one_percent_equivalent_fps\r\n");
            tool.ReportAddText("metric@still: timeline phases 0-60 and 181-239; metric@moving: phases 61-180.\r\n");
            std::wstring report=tool.ReportGetDir();while(!report.empty()&&(report.back()==L'\\'||report.back()==L'/'))report.pop_back();
            static const wchar_t *dirs[]={L"/capture/",L"/diagnostic/",L"/smoke/",L"/timing/",L"/profile/",L"/sample/"};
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
                    std::vector<const char*> names={"WholeFrame","SMAA"};
                    if(m_phase==Phase::Profile)for(const char *n:{"SP_Edge","SP_Weights","SP_Blend"})names.push_back(n);
                    for(const auto name:names) {
                        const double t=Time(name);if(!std::isfinite(t)||t<=0)m_failed=true;
                        m_samples[name].push_back(t);
                        const int p=m_frame%240;m_samples[std::string(name)+(p>=61&&p<=180?"@moving":"@still")].push_back(t);
                    }
                }
                ++m_frame;
                if(m_frame>=(Capturing()?240:m_measureFrames)) {
                    if(!Capturing())for(auto& kv:m_samples)Summarize(tool,kv.first,kv.second);
                    if(++m_slot==int(m_modes.size())){m_slot=0;++m_run;}
                    if(m_run==(Capturing()?1:m_repeats)){Finish(tool);return;}Configure();
                }
            }
        }
        const int phase=m_frame<0?0:m_frame%240;
        m_parent.GetFlythroughCameraController()->SetPlayTime(2.0f+float(vaMath::Clamp(phase-60,0,120))/60.0f);
    }
    void OnRender(AutoBenchTool&) override {}
    void OnRenderComparePoint(AutoBenchTool& tool,vaImageCompareTool&,vaRenderDeviceContext& ctx,const shared_ptr<vaTexture>& color,shared_ptr<vaPostProcess>&) override {
        if(m_done)return;m_rendered=true;const auto s=m_parent.GetSMAA();const auto& c=Current();
        bool ok=m_parent.Settings().CurrentAAOption==CMAA2Sample::AAType::SMAA&&s->IsSpatialOnly(c.adaptive)&&s->IsAdaptiveResearchApplied()&&s->GetEdgeFormatInUse()!=0&&s->GetPresetInUse()==c.preset;
        if(color->GetSizeX()!=1920||color->GetSizeY()!=1061){ok=false;tool.ReportAddRowValues({"failed_size",c.name,std::to_string(m_frame),std::to_string(color->GetSizeX()),std::to_string(color->GetSizeY()),"FAIL"});}
        if(!ok)tool.ReportAddRowValues({"failed_state",c.name,std::to_string(m_frame),"FAIL"});
        m_failed=m_failed||!ok;
        if(ok&&m_reportedFormat.find(c.name)==m_reportedFormat.end()) {
            m_reportedFormat[c.name]=s->GetEdgeFormatInUse();
            tool.ReportAddRowValues({"edge_format",c.name,std::to_string(s->GetEdgeFormatInUse())});
        }
        if(!Capturing()||m_frame<0)return;
        if(m_phase==Phase::Sample&&m_frame%10!=0)return;
        const auto dir=m_output+vaStringTools::SimpleWiden(c.name)+L"/";vaFileTools::EnsureDirectoryExists(dir);
        const auto stem=dir+vaStringTools::SimpleWiden(vaStringTools::Format("frame_%05d",m_frame));
        if(!color->SaveToPNGFile(ctx,stem+L".png"))m_failed=true;
        const bool dump=(m_phase==Phase::Diagnostic||m_phase==Phase::Sample)&&m_frame%10==0;
        const int parts=m_phase==Phase::Diagnostic?vaSMAAWrapper::DumpAll:
            vaSMAAWrapper::DumpCount|(m_slot<3?vaSMAAWrapper::DumpWeights:0)|(m_slot==0?vaSMAAWrapper::DumpInputs:0);
        if(dump&&!s->DumpDiagnostics(ctx,stem,parts)) {
            m_failed=true;tool.ReportAddRowValues({"failed_dump",c.name,std::to_string(m_frame),"FAIL"});
        }
    }
    bool IsDone(AutoBenchTool&) const override {return m_done;}
    float GetProgress() const override {return float(m_slot)/float(m_modes.size());}
};

static void QueueAdaptiveTierValidation(CMAA2Sample& parent,AutoBenchTool& tool) {
    using Phase=BenchItemAdaptiveTierValidation::Phase;
    static const std::pair<const wchar_t*,Phase> commands[]={
        {L"smaaAdaptiveTierCapture",Phase::Capture},{L"smaaAdaptiveTierDiagnostic",Phase::Diagnostic},
        {L"smaaAdaptiveTierSmoke",Phase::Smoke},{L"smaaAdaptiveTierBenchmark",Phase::Benchmark},{L"smaaAdaptiveTierProfile",Phase::Profile},
        {L"smaaAdaptiveTierSample",Phase::Sample}};
    for(const auto& p:parent.GetApplication().GetCommandLineParameters()) {
        for(const auto& command:commands) {
            if(_wcsicmp(p.first.c_str(),command.first)!=0)continue;
            std::wistringstream input(p.second);std::wstring scene,output,set;input>>scene>>output>>set;
            if((scene!=L"bistro"&&scene!=L"minecraft")||output.empty()){VA_LOG_ERROR("Expected scene, output path without spaces and mode set");return;}
            auto item=std::make_shared<BenchItemAdaptiveTierValidation>(parent,command.second,scene==L"minecraft",output,set.empty()?std::string("core"):vaStringTools::SimpleNarrow(set));
            if(!item->Valid()){VA_LOG_ERROR("Unknown mode set (core, sweep, all, file:<path>) or unreadable mode file");return;}
            tool.AddTask(item);return;
        }
    }
}
