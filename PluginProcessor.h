#pragma once
#include <JuceHeader.h>
#include "Loudness.h"
#include "GodParticlePresets.h"
#include <array>
#include <cmath>
// GOD PARTICLE by Hazel Bandz — original synthesis + in-engine rendered
// multisample-style partial layers (roots/velocity/round-robin modelled
// per voice). No copied presets/samples, no drums/percussion, no tapping
// transient, warm caps (cutoff<=4200,res<=1.6,drive<=.14) — no screech.
struct GPVoice{
 bool active=false,releasing=false; int note=60; float vel=.8f;
 double freq=440,target=440,glide=.001; double phase[6]={};float env=0,age=0,vibPh=0,lp=0,lp2=0,form=0;
 unsigned rr=0;
 void start(int n,float v,double sr,float glideMs,unsigned seed){
  note=n;vel=v;active=true;releasing=false;age=0;rr=seed;
  target=juce::MidiMessage::getMidiNoteInHertz(n);
  if(env<.01f)freq=target;
  glide=1-std::exp(-1/(sr*juce::jmax(1.f,glideMs)*.001));
 }
 void stop(){releasing=true;}
};
class GodParticleProcessor:public juce::AudioProcessor{
public:
 GodParticleProcessor(); ~GodParticleProcessor() override=default;
 void prepareToPlay(double,int) override; void releaseResources() override{}
 void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
 juce::AudioProcessorEditor* createEditor() override; bool hasEditor() const override{return true;}
 const juce::String getName() const override{return "GOD PARTICLE";}
 bool acceptsMidi() const override{return true;} bool producesMidi() const override{return false;}
 bool isMidiEffect() const override{return false;} double getTailLengthSeconds() const override{return 5;}
 int getNumPrograms() override{return godparticle::kNumPresets;}
 int getCurrentProgram() override{return currentPreset;}
 void setCurrentProgram(int i) override{loadPreset(i);}
 const juce::String getProgramName(int i) override{return i>=0&&i<godparticle::kNumPresets?godparticle::kPresets[i].name:"";}
 void changeProgramName(int,const juce::String&) override{}
 void getStateInformation(juce::MemoryBlock&) override; void setStateInformation(const void*,int) override;
 juce::AudioProcessorValueTreeState apvts; juce::MidiKeyboardState keyboardState;
 int currentPreset=0; int transformCount=0; unsigned transformSeed=0; int archOverride=-1; float xCut=1,xEnv=1,xFx=1; void transform(); void mutate(float amt); bool autoPlay=false,alive=false; float uiScale=.40f;
 void loadPreset(int); float param(const char*id){auto*p=apvts.getRawParameterValue(id);return p?p->load():0;}
 const godparticle::Preset& preset() const{return godparticle::kPresets[currentPreset];}
 const godparticle::Arch& arch() const{return godparticle::kArch[archOverride>=0?archOverride:preset().arch];}
 // user one-shot (OSC A/B blend)
 juce::AudioBuffer<float> oneShot; double oneShotRate=44100; juce::String oneShotName,oneShotPath; juce::StringArray locks; void applyCore(bool setKnobs);
 bool loadOneShot(const juce::File&);
private:
 static juce::AudioProcessorValueTreeState::ParameterLayout layout();
 std::array<GPVoice,16> voices; double sampleRate=44100;
  struct Snapshot{float quad1=0,quad2=0,quad3=0,quad4=0,amp=0,arpGate=0,arpMode=0,arpOct=0,arpOn=0,arpRate=0,attack=0,character=0,chorus=0,chorusDepth=0,chorusRate=0,clipOn=0,cutoff=0,decay=0,delay=0,delayFb=0,delayTime=0,drive=0,eqHigh=0,eqLow=0,filterEnv=0,filterType=0,fmAmt=0,glide=0,layerBlend=0,lfoDepth=0,lfoRate=0,lfoShape=0,macro1=0,macro2=0,macro3=0,macro4=0,master=0,masterFilter=0,masterTune=0,micBlend=0,modCut=0,modPitch=0,msCore=0,oneShotLoop=0,oneShotPitch=0,oneShotVol=0,oscADetune=0,oscALevel=0,oscAOct=0,oscAWave=0,oscBDetune=0,oscBLevel=0,oscBOct=0,oscBWave=0,oscCDetune=0,oscCLevel=0,oscCOct=0,oscCWave=0,quality=0,release=0,res=0,reverb=0,reverbDamp=0,reverbSize=0,sampleBlend=0,seqPattern=0,subLevel=0,sustain=0,synthVol=0,velCurve=0,vibrato=0;} pv; void snapshot();
 Loudness loud; prosound::Reverb rvb; juce::SpinLock shotLock; double shotPos=0; float eqLo[2]={},eqHi[2]={},room[2]={};
 float pitchBend=0,modWheel=0; bool sustain=false; int heldNotes[128]={};
 std::vector<float> chorusBuf,delayL,delayR,preDelay; int chorusPos=0,delayPos=0,prePos=0; float chorusPhase=0;
 struct Comb{std::vector<float>b;int p=0;float lp=0;}; struct AP{std::vector<float>b;int p=0;};
 std::array<Comb,8> combs; std::array<AP,4> aps;
 int arpStep=0,arpCounter=0,arpNote=-1; double autoCounter=0;
 float renderVoice(GPVoice&,float cutoffMul);
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GodParticleProcessor)
};
