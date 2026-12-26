// Takes the user guide's panel pictures. Copy over plugin/preview/preview.cpp, build FractalGardenPreview, run with an output folder.
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <fg/Presets.h>
#include <iostream>
using namespace juce;
struct Host : AudioPlayHead {
    double ppq = 0;
    Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setIsPlaying(true); p.setBpm(118); p.setPpqPosition(ppq); p.setTimeSignature(TimeSignature{4,4}); return p; }
};
static void wait(int ms){ MessageManager::getInstance()->runDispatchLoopUntil(ms); }
static void set(AudioProcessor& p,const char* id,float v){ for(auto* q:p.getParameters()) if(auto* w=dynamic_cast<RangedAudioParameter*>(q)) if(w->paramID==id){w->setValueNotifyingHost(w->convertTo0to1(v));return;} std::cout<<"NO "<<id<<std::endl; }
static void shot(Component& c,const File& f){ auto i=c.createComponentSnapshot(c.getLocalBounds(),true,2.0f); f.deleteFile(); FileOutputStream o(f); PNGImageFormat png; png.writeImageToStream(i,o); }
int main(int argc,char** argv){
    ScopedJuceInitialiser_GUI gui; File out{String(argv[1])}; out.createDirectory();
    Host host; long long clock=0; const double sr=48000, pps=118.0/60/48000;
    auto pp=std::make_unique<FractalGardenProcessor>(); auto& p=*pp; p.setPlayConfigDetails(0,0,sr,512); p.prepareToPlay(sr,512); p.setPlayHead(&host);
    p.setSharedPatternFolder(out.getChildFile("share"));
    auto run=[&](double quarters){ AudioBuffer<float> a(0,512); long long end=clock+(long long)(quarters/pps); for(;clock<end;clock+=512){ host.ppq=clock*pps; MidiBuffer m; p.processBlock(a,m); wait(0);} };
    p.loadPreset(20); wait(200); set(p,"patternSave",1); wait(400); set(p,"patternShare",1); wait(400);
    FractalGardenEditor ed(p); ed.setSize(1200,800); auto* panel=ed.getStyledPanel(); panel->setTransform({}); panel->setBounds(0,0,1200,800);
    auto snap=[&](const char* n){ panel->refreshNow(); wait(30); run(0.05); panel->refreshNow(); wait(20); shot(*panel,out.getChildFile(String(n)+".png")); };
    run(0.6); snap("full");
    p.setEditorTab(1); snap("gate"); p.setEditorTab(4); snap("mod"); p.setEditorTab(0);
    set(p,"knobMode",1); set(p,"microRatchet",0.2f); set(p,"microSlew",0.35f); snap("micro"); set(p,"microRatchet",0); set(p,"microSlew",0);
    set(p,"knobMode",2); set(p,"perfRatchet",0.3f); set(p,"perfSlew",0.7f); set(p,"perfMutate",0.75f); snap("perf");
    set(p,"perfRatchet",0); set(p,"perfSlew",0); set(p,"perfMutate",0); set(p,"knobMode",0);
    set(p,"order",10); panel->refreshNow(); panel->openChance(true); snap("chance"); panel->openChance(false); set(p,"order",0);
    panel->openSettings(true); snap("settings"); panel->openSettings(false);
    for(int i=0;i<fg::kNumPresets;++i){ auto pr=fg::makePreset(i); std::cout<<"P|"<<pr.name<<"|"<<pr.instrument<<"|"<<pr.hear<<std::endl; }
    return 0;
}
