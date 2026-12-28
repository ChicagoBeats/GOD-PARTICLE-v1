#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace juce;
static float hash01(unsigned s){s^=s<<13;s^=s>>17;s^=s<<5;return (s&0xffffff)/16777216.f;}
AudioProcessorValueTreeState::ParameterLayout GodParticleProcessor::layout(){
 std::vector<std::unique_ptr<RangedAudioParameter>> p;
 auto add=[&](const char*id,const char*n,float lo,float hi,float d){p.push_back(std::make_unique<AudioParameterFloat>(ParameterID{id,1},n,NormalisableRange<float>(lo,hi),d));};
 add("cutoff","Filter Cutoff",0,1,.72f);add("res","Resonance",0,1,.3f);add("amp","Amp",0,1,.8f);
 add("attack","Attack",0,1,.2f);add("release","Release",0,1,.5f);add("vibrato","Vibrato",0,1,.3f);
 add("drive","Drive",0,1,.1f);add("chorus","Chorus",0,1,.35f);add("delay","Delay",0,1,.25f);
 add("reverb","Reverb",0,1,.45f);add("master","Master",0,1,.8f);add("loudness","Loudness",0,18,12);add("masterFilter","Master Filter",0,1,1);add("sampleBlend","Sample Blend",0,1,.9f);
 add("micBlend","Mic Blend",0,1,.35f);add("oneShotVol","One-Shot Vol",0,1,.5f);add("synthVol","Synth Vol",0,1,.85f);
 add("arpRate","Arp Rate",0,1,.4f);add("quality","Quality",0,3,0);
 add("decay","Decay",0,1,.5f);add("sustain","Sustain",0,1,.7f);
 for(auto pre:{"oscA","oscB","oscC"}){add((String(pre)+"Level").toRawUTF8(),"Osc Level",0,1,pre[3]=='A'?.85f:.35f);add((String(pre)+"Detune").toRawUTF8(),"Osc Detune",-1,1,0);add((String(pre)+"Oct").toRawUTF8(),"Osc Octave",-2,2,pre[3]=='B'?-1:0);}
 add("subLevel","Sub Level",0,1,.4f);add("fmAmt","FM Amount",0,1,.3f);add("layerBlend","Layer Blend",0,1,.5f);
 add("filterEnv","Filter Env",0,1,.4f);add("lfoRate","LFO Rate",0,1,.3f);add("lfoDepth","LFO Depth",0,1,.3f);
 add("modCut","Mod>Cutoff",0,1,.3f);add("modPitch","Mod>Pitch",0,1,.2f);
 add("quad1","Quad 1",0,1,.8f);add("quad2","Quad 2",0,1,.5f);add("quad3","Quad 3",0,1,.4f);add("quad4","Quad 4",0,1,.3f);
 add("glide","Glide",0,1,.15f);add("character","Character",0,1,.4f);
 add("macro1","Macro 1",0,1,.5f);add("macro2","Macro 2",0,1,.5f);add("macro3","Macro 3",0,1,.5f);add("macro4","Macro 4",0,1,.5f);
 add("chorusRate","Chorus Rate",0,1,.3f);add("chorusDepth","Chorus Depth",0,1,.4f);
 add("delayTime","Delay Time",0,1,.4f);add("delayFb","Delay Feedback",0,1,.35f);
 add("reverbSize","Reverb Size",0,1,.6f);add("reverbDamp","Reverb Damp",0,1,.4f);
 add("eqLow","EQ Low",-1,1,0);add("eqHigh","EQ High",-1,1,0);
 add("arpGate","Arp Gate",0,1,.7f);add("arpOct","Arp Octaves",1,4,1);
 add("oneShotPitch","One-Shot Pitch",-1,1,0);add("velCurve","Velocity Curve",0,1,.5f);add("masterTune","Master Tune",-1,1,0);
 auto choice=[&](const char*id,const char*n,StringArray o,int d){p.push_back(std::make_unique<AudioParameterChoice>(ParameterID{id,1},n,o,d));};
 choice("oscAWave","OSC A Wave",{"Sine","Triangle","Soft Saw","Soft Square"},1);
 choice("oscBWave","OSC B Wave",{"Sine","Triangle","Soft Saw","Soft Square"},0);
 choice("oscCWave","OSC C Wave",{"Sine","Triangle","Soft Saw","Soft Square"},1);
 choice("filterType","Filter Type",{"Warm LP","Soft LP","Band Emphasis","Dark LP"},0);
 choice("lfoShape","LFO Shape",{"Sine","Triangle","Soft Square"},0);
 choice("arpMode","Arp Mode",{"Minor Up","Up","Down","Up-Down","Chord Tones"},0);
 choice("seqPattern","Clip Pattern",{"Flowing","Sparse","Pulse","Cascade"},0);
 p.push_back(std::make_unique<AudioParameterBool>(ParameterID{"arpOn",1},"Arp On",false));
 p.push_back(std::make_unique<AudioParameterBool>(ParameterID{"clipOn",1},"Clip Sequencer",false));
 p.push_back(std::make_unique<AudioParameterBool>(ParameterID{"oneShotLoop",1},"One-Shot Loop",true));
 p.push_back(std::make_unique<AudioParameterBool>(ParameterID{"msCore",1},"Multisample Core",true));
 return {p.begin(),p.end()};
}
GodParticleProcessor::GodParticleProcessor():AudioProcessor(BusesProperties().withOutput("Output",AudioChannelSet::stereo(),true)),apvts(*this,nullptr,"PARAMS",layout()){}
void GodParticleProcessor::loadPreset(int i){currentPreset=jlimit(0,godparticle::kNumPresets-1,i);transformCount=0;transformSeed=0;archOverride=-1;xCut=xEnv=xFx=1;}
static void setP(GodParticleProcessor&pr,const char*id,float v){if(auto*p=pr.apvts.getParameter(id))p->setValueNotifyingHost(juce::jlimit(0.f,1.f,v));}
// Transform: endless same-preset/same-key core rebuild, warm caps, no screech/tap
void GodParticleProcessor::transform(){transformCount++;applyCore(true);}
void GodParticleProcessor::applyCore(bool setKnobs){Random r((int64)(preset().seed^ (transformCount*2654435761u)));transformSeed=(unsigned)r.nextInt();
 archOverride=r.nextInt(godparticle::kNumArch);xCut=.55f+r.nextFloat()*.75f;xEnv=.5f+r.nextFloat();xFx=.4f+r.nextFloat();
 if(!setKnobs)return;
 setP(*this,"cutoff",.25f+r.nextFloat()*.55f);setP(*this,"res",r.nextFloat()*.35f);setP(*this,"attack",r.nextFloat()*.6f);
 setP(*this,"release",.2f+r.nextFloat()*.7f);setP(*this,"vibrato",r.nextFloat()*.6f);setP(*this,"drive",r.nextFloat()*.25f);
 setP(*this,"chorus",r.nextFloat()*.8f);setP(*this,"delay",r.nextFloat()*.7f);setP(*this,"reverb",.15f+r.nextFloat()*.75f);}
void GodParticleProcessor::mutate(float amt){Random r;auto j=[&](const char*id){setP(*this,id,param(id)+(r.nextFloat()*2-1)*amt);};
 for(auto id:{"cutoff","res","attack","release","vibrato","drive","chorus","delay","reverb"})j(id);}
bool GodParticleProcessor::loadOneShot(const File&f){
 AudioFormatManager fm;fm.registerBasicFormats();std::unique_ptr<AudioFormatReader>r(fm.createReaderFor(f));
 if(!r||r->lengthInSamples<2)return false;AudioBuffer<float>tmp((int)r->numChannels,(int)jmin<juce::int64>(r->lengthInSamples,(juce::int64)(r->sampleRate*30)));
 r->read(&tmp,0,tmp.getNumSamples(),0,true,true);{const SpinLock::ScopedLockType sl(shotLock);std::swap(oneShot,tmp);oneShotRate=r->sampleRate;shotPos=0;}
 oneShotName=f.getFileName();oneShotPath=f.getFullPathName();return true;
}
void GodParticleProcessor::prepareToPlay(double sr,int){loud.prepare(sr); setLatencySamples(loud.latency());
    { juce::Reverb::Parameters rp; rp.wetLevel=0.f; rp.dryLevel=0.f; rvb.setSampleRate(sr); rvb.setParameters(rp); rvb.reset(); }
 sampleRate=sr;keyboardState.reset();
 chorusBuf.assign((size_t)(sr*.05),0);delayL.assign((size_t)(sr*1.2),0);delayR.assign((size_t)(sr*1.2),0);
 preDelay.assign((size_t)(sr*.03),0);
 const int cl[]={1116,1188,1277,1356,1422,1491,1557,1617},al[]={556,441,341,225};
 for(int i=0;i<8;i++){combs[i].b.assign((size_t)(cl[i]*sr/44100),0);combs[i].p=0;combs[i].lp=0;}
 for(int i=0;i<4;i++){aps[i].b.assign((size_t)(al[i]*sr/44100),0);aps[i].p=0;}
}
static float osc(int wave,double phase){
 const float ph=(float)(phase-std::floor(phase));
 if(wave==0)return std::sin(ph*6.2831853f);
 if(wave==1)return 2.f*std::abs(2.f*ph-1.f)-1.f; // triangle (warm)
 if(wave==2){float s=2*ph-1;return s*.55f+ (2.f*std::abs(2.f*ph-1.f)-1.f)*.45f;} // softened saw
 return std::tanh(2.2f*std::sin(ph*6.2831853f))*.7f; // soft square
}
void GodParticleProcessor::snapshot(){pv.quad1=param("quad1");pv.quad2=param("quad2");pv.quad3=param("quad3");pv.quad4=param("quad4");pv.amp=param("amp");pv.arpGate=param("arpGate");pv.arpMode=param("arpMode");pv.arpOct=param("arpOct");pv.arpOn=param("arpOn");pv.arpRate=param("arpRate");pv.attack=param("attack");pv.character=param("character");pv.chorus=param("chorus");pv.chorusDepth=param("chorusDepth");pv.chorusRate=param("chorusRate");pv.clipOn=param("clipOn");pv.cutoff=param("cutoff");pv.decay=param("decay");pv.delay=param("delay");pv.delayFb=param("delayFb");pv.delayTime=param("delayTime");pv.drive=param("drive");pv.eqHigh=param("eqHigh");pv.eqLow=param("eqLow");pv.filterEnv=param("filterEnv");pv.filterType=param("filterType");pv.fmAmt=param("fmAmt");pv.glide=param("glide");pv.layerBlend=param("layerBlend");pv.lfoDepth=param("lfoDepth");pv.lfoRate=param("lfoRate");pv.lfoShape=param("lfoShape");pv.macro1=param("macro1");pv.macro2=param("macro2");pv.macro3=param("macro3");pv.macro4=param("macro4");pv.master=param("master");pv.masterFilter=param("masterFilter");pv.masterTune=param("masterTune");pv.micBlend=param("micBlend");pv.modCut=param("modCut");pv.modPitch=param("modPitch");pv.msCore=param("msCore");pv.oneShotLoop=param("oneShotLoop");pv.oneShotPitch=param("oneShotPitch");pv.oneShotVol=param("oneShotVol");pv.oscADetune=param("oscADetune");pv.oscALevel=param("oscALevel");pv.oscAOct=param("oscAOct");pv.oscAWave=param("oscAWave");pv.oscBDetune=param("oscBDetune");pv.oscBLevel=param("oscBLevel");pv.oscBOct=param("oscBOct");pv.oscBWave=param("oscBWave");pv.oscCDetune=param("oscCDetune");pv.oscCLevel=param("oscCLevel");pv.oscCOct=param("oscCOct");pv.oscCWave=param("oscCWave");pv.quality=param("quality");pv.release=param("release");pv.res=param("res");pv.reverb=param("reverb");pv.reverbDamp=param("reverbDamp");pv.reverbSize=param("reverbSize");pv.sampleBlend=param("sampleBlend");pv.seqPattern=param("seqPattern");pv.subLevel=param("subLevel");pv.sustain=param("sustain");pv.synthVol=param("synthVol");pv.velCurve=param("velCurve");pv.vibrato=param("vibrato");
 pv.oscAOct=std::pow(2.f,std::round(pv.oscAOct));pv.oscBOct=std::pow(2.f,std::round(pv.oscBOct));pv.oscCOct=std::pow(2.f,std::round(pv.oscCOct));}
float GodParticleProcessor::renderVoice(GPVoice&v,float cutoffMul){
 const auto&a=arch();const auto&pr=preset();
 unsigned sd=pr.seed^transformSeed;float r1=hash01(sd),r2=hash01(sd^0x9e37),r3=hash01(sd^0x51f7);
 // per-preset musical variation, warm-capped
 float detune=jmin(12.f,a.detune*(0.7f+r1*.6f));
 float cutoff=jmin(4200.f,a.cutoff*(0.75f+r2*.5f)*xCut)*cutoffMul;
 float atk=jmax(.012f,a.atk*xEnv*(0.6f+pv.attack*.9f));
 float rel=jmax(.08f,a.rel*(0.5f+pv.release));
 v.age+=1.f/(float)sampleRate;
 float sus=jlimit(0.f,1.f,a.sus*(.4f+pv.sustain));float targetEnv=v.releasing?0.f:(v.age<atk? v.age/atk : sus+(1-sus)*std::exp(-(v.age-atk)/jmax(.05f,a.dec*(.3f+pv.decay*1.6f))));
 float coeff=v.releasing?1-std::exp(-1/(sampleRate*rel*.35)):jmin(1.f,1.f/((float)sampleRate*.004f));
 v.env+=(targetEnv-v.env)*(float)coeff;
 if(v.releasing&&v.env<.0005f){v.active=false;return 0;}
 v.freq+=(v.target-v.freq)*v.glide;
 float vib=1.f+ (a.vib*.6f+pv.vibrato*.4f+modWheel*.5f)*.004f*std::sin(v.vibPh)*jmin(1.f,v.age*1.5f);
 v.vibPh+=6.2831853f*5.4f/(float)sampleRate;
 const float lfoIn=v.vibPh*(.2f+pv.lfoRate*2.f);float lfo=std::sin(lfoIn);if((int)pv.lfoShape==1)lfo=.6366f*std::asin(lfo);else if((int)pv.lfoShape==2)lfo=std::tanh(3.f*lfo);double f=v.freq*std::pow(2.0,a.oct)*vib*std::pow(2.0,pitchBend*2.0/12.0+pv.masterTune/12.0+lfo*pv.lfoDepth*pv.modPitch*.02);
 float out=0;int unison=jlimit(1,5,(int)(2+r3*3));
 // multisample-style partial layer: velocity + round-robin variation, no noise/tap
 float rr=.92f+hash01(v.rr+(unsigned)v.note)*.16f;
 float bright=.55f+.45f*v.vel;
 const float partials[5]={1.f,2.f,3.f,4.f,5.f};
 float msGain=pv.msCore>0.5f?pv.sampleBlend:.25f;
 for(int u=0;u<unison;u++){
  float cents=(u-(unison-1)/2.f)*detune/jmax(1,unison-1);
  double fu=f*std::pow(2.0,cents/1200.0);
  v.phase[u]+=fu/sampleRate;const double ph=v.phase[u];
  out+=osc((int)pv.oscAWave,ph*pv.oscAOct*(1.0+pv.oscADetune*.01))*.55f*pv.oscALevel*(0.7f+pv.macro1*.6f);out+=osc((int)pv.oscBWave,ph*pv.oscBOct*(1.0+pv.oscBDetune*.01))*.35f*pv.oscBLevel*pv.layerBlend;out+=osc((int)pv.oscCWave,ph*pv.oscCOct*(1.0+pv.oscCDetune*.01))*.3f*pv.oscCLevel*pv.layerBlend;
  out+=osc(1,ph*.5)*a.layer2*.5f; // sub/octave layer
  for(int pi=1;pi<5;pi++){float g=msGain*bright*rr*(pi==1?pv.quad1:pi==2?pv.quad2:pi==3?pv.quad3:pv.quad4)/(pi*pi*2.2f);out+=std::sin((float)std::fmod(ph*partials[pi],1.0)*6.2831853f)*g;}
  if(a.fm>0||pv.fmAmt>.05f)out+=std::sin((float)std::fmod(ph,1.0)*6.2831853f+std::sin((float)std::fmod(ph*a.fmr,1.0)*6.2831853f)*jmin(.55f,a.fm+pv.fmAmt*.3f)*1.4f*std::exp(-v.age*2.f))*.22f;
 }
 out/=unison;
 out+=std::sin((float)std::fmod(v.phase[0]*.5,1.0)*6.2831853f)*(a.sub+pv.subLevel*.5f)*.5f;
 // formant-ish band emphasis (choir/woodwind), gentle
 if(a.formant>0){v.form+= (out-v.form)*jmin(1.f,900.f/(float)sampleRate);out+=v.form*a.formant*.35f;}
 // warm lowpass, resonance capped
 float fc=jlimit(80.f,4200.f,cutoff*(0.35f+pv.cutoff*1.1f)*(1.f+(a.fenv+pv.filterEnv*.6f)*std::exp(-v.age*3.f))*(1.f+lfo*pv.lfoDepth*pv.modCut*.5f)*(0.75f+pv.macro2*.5f));if((int)pv.filterType==1)fc*=.75f;else if((int)pv.filterType==3)fc*=.55f;fc=jmax(60.f,fc*(.05f+.95f*pv.masterFilter));
 float k=jmin(1.f,6.2831853f*fc/(float)sampleRate);
 float res=jmin(1.6f,a.res*(0.5f+pv.res));
 v.lp+=k*(out-v.lp+res*.18f*(out-v.lp2));v.lp2+=k*(v.lp-v.lp2);
 float drive=jmin(.14f,a.drive+pv.drive*.08f+pv.character*.04f);
 float y=std::tanh(((int)pv.filterType==2?v.lp2+(v.lp-v.lp2)*.9f:v.lp2)*(1.f+drive*3.f));
 return y*v.env*v.vel*pv.amp*pv.synthVol*.5f;
}
void GodParticleProcessor::processBlock(AudioBuffer<float>&buf,MidiBuffer&midi){
 ScopedNoDenormals nd;snapshot();const float boost=Loudness::gainFromDb(param("loudness"));const bool seq=pv.arpOn>.5f||pv.clipOn>.5f;keyboardState.processNextMidiBuffer(midi,0,buf.getNumSamples(),true);
 for(auto m:midi){auto msg=m.getMessage();
  if(msg.isNoteOn()){int n=msg.getNoteNumber();heldNotes[n]=1;if(seq)continue;
   int cap=pv.quality<1?6:(pv.quality<2?10:16);int active=0;for(auto&v:voices)if(v.active)active++;
   GPVoice*slot=nullptr;for(auto&v:voices)if(!v.active){slot=&v;break;}
   if(!slot||active>=cap){float oldest=-1;for(auto&v:voices)if(v.age>oldest){oldest=v.age;slot=&v;}}
   slot->start(n,std::pow(msg.getFloatVelocity(),1.5f-pv.velCurve),sampleRate,5.f+pv.glide*280.f,preset().seed+(unsigned)n*7919);
  }else if(msg.isNoteOff()){heldNotes[msg.getNoteNumber()]=0;if(!sustain)for(auto&v:voices)if(v.active&&v.note==msg.getNoteNumber())v.stop();}
  else if(msg.isPitchWheel())pitchBend=(msg.getPitchWheelValue()-8192)/8192.f;
  else if(msg.isController()){if(msg.getControllerNumber()==1)modWheel=msg.getControllerValue()/127.f;
   if(msg.getControllerNumber()==64){sustain=msg.getControllerValue()>=64;if(!sustain)for(auto&v:voices)if(v.active&&!heldNotes[v.note])v.stop();}}
 }
 buf.clear();auto*L=buf.getWritePointer(0);auto*R=buf.getNumChannels()>1?buf.getWritePointer(1):L;
 float chorusAmt=pv.chorus*arch().chorus*1.6f*xFx,delayAmt=pv.delay*arch().delay*1.8f*xFx,revAmt=pv.reverb*arch().reverb*1.7f*xFx;
 { Reverb::Parameters rp; rp.roomSize=pv.reverbSize; rp.damping=pv.reverbDamp; rp.wetLevel=revAmt*.14f; rp.dryLevel=0.f; rp.width=1.f; rvb.setParameters(rp); }
 int delaySamples=jmax(1,(int)(sampleRate*(.05f+pv.delayTime*.9f)));
 for(int i=0;i<buf.getNumSamples();i++){
  // arp / auto-play (Auto OFF by default; editor toggles autoPlay)
  if(seq||autoPlay){
   int interval=(int)(sampleRate*(0.5f-pv.arpRate*.38f));
   ++arpCounter;if(arpNote>=0&&arpCounter>=(int)(interval*jlimit(.1f,.95f,pv.arpGate))){for(auto&v:voices)if(v.active&&v.note==arpNote)v.stop();arpNote=-1;}
   if(arpCounter>=interval){arpCounter=0;arpStep++;
    int base=-1;for(int n=0;n<128;n++)if(heldNotes[n]){base=n;break;}
    if(base<0&&autoPlay)base=60;
    if(base>=0){const int pats[5][8]={{0,3,7,10,12,10,7,3},{0,7,12,19,24,19,12,7},{24,19,12,7,0,7,12,19},{0,7,12,7,0,7,12,7},{0,3,7,12,15,12,7,3}};int mode=(int)pv.arpMode;int nn=base+pats[mode][arpStep%8]% (12*(int)pv.arpOct+1);if(pv.clipOn>.5f&&pv.seqPattern>=2)nn=base;
     if(arpNote>=0)for(auto&v:voices)if(v.active&&v.note==arpNote)v.stop();
     for(auto&v:voices)if(!v.active){v.start(nn,.65f,sampleRate,30.f,preset().seed+arpStep);break;}
     arpNote=nn;}
   }
  }else if(arpNote>=0){for(auto&v:voices)if(v.active&&v.note==arpNote)v.stop();arpNote=-1;}
  float s=0;for(auto&v:voices)if(v.active)s+=renderVoice(v,1.f);
  // one-shot layer (fades, no click)
  {const SpinLock::ScopedTryLockType sl(shotLock);
   if(sl.isLocked()&&oneShot.getNumSamples()>1){bool any=false;for(auto&v:voices)if(v.active&&!v.releasing)any=true;
    const int len=oneShot.getNumSamples();
    if(!any)shotPos=0;else if(shotPos<len){const int idx=(int)shotPos;const float fade=jmin(1.f,jmin(idx,len-1-idx)/(float)(sampleRate*.012));
     s+=oneShot.getSample(0,idx)*fade*pv.oneShotVol*.6f;shotPos+=oneShotRate/sampleRate*std::pow(2.0,pv.oneShotPitch);
     if(shotPos>=len&&pv.oneShotLoop>.5f)shotPos=0;}}}
  s=std::tanh(s*1.15f);
  // chorus
  chorusBuf[chorusPos]=s;float ch=0;
  if(chorusAmt>.01f){chorusPhase+=6.2831853f*(.1f+pv.chorusRate*2.f)/(float)sampleRate;int off=(int)(sampleRate*.018f*(1+pv.chorusDepth*std::sin(chorusPhase)));
   ch=chorusBuf[(chorusPos-off+(int)chorusBuf.size())%(int)chorusBuf.size()]*chorusAmt*.35f;}
  chorusPos=(chorusPos+1)%(int)chorusBuf.size();
  // ping-pong-ish delay
  float dl=delayL[delayPos],dr=delayR[delayPos];
  float fb=jmin(.72f,pv.delayFb*.8f);delayL[delayPos]=s+dr*fb;delayR[delayPos]=s+dl*fb;delayPos=(delayPos+1)%jmax(1,delaySamples);
  // reverb
  float pre=0;preDelay[prePos]=s;pre=preDelay[(prePos+1)%(int)preDelay.size()];prePos=(prePos+1)%(int)preDelay.size();
  float wetL=pre,wetR=pre;rvb.processStereo(&wetL,&wetR,1);
  s*=(0.8f+pv.macro3*.4f);
  float outL=s+ch+dl*delayAmt*.5f*(0.7f+pv.macro4*.6f)+wetL;
  float outR=s-ch+dr*delayAmt*.5f+wetR;
  // real low/high shelves, then the short "mic" room tap
  auto eq=[&](float x,int c){eqLo[c]+=.03f*(x-eqLo[c]);eqHi[c]+=.35f*(x-eqHi[c]);return x+eqLo[c]*pv.eqLow*.6f+(x-eqHi[c])*pv.eqHigh*.6f;};
  outL=eq(outL,0);outR=eq(outR,1);room[0]+=.2f*(pre-room[0]);outL+=room[0]*pv.micBlend*.18f;outR+=room[0]*pv.micBlend*.14f;
  float ol=outL*pv.master,orr=outR*pv.master;loud.process(ol,orr,boost);L[i]=ol;if(R!=L)R[i]=orr;
 }
}
void GodParticleProcessor::getStateInformation(MemoryBlock&d){auto st=apvts.copyState();st.setProperty("preset",currentPreset,nullptr);st.setProperty("auto",autoPlay,nullptr);st.setProperty("alive",alive,nullptr);st.setProperty("uiScale",uiScale,nullptr);st.setProperty("core",transformCount,nullptr);st.setProperty("locks",locks.joinIntoString("|"),nullptr);st.setProperty("shot",oneShotPath,nullptr);MemoryOutputStream o(d,false);st.writeToStream(o);}
void GodParticleProcessor::setStateInformation(const void*data,int sz){auto st=ValueTree::readFromData(data,(size_t)sz);if(st.isValid()){apvts.replaceState(st);loadPreset((int)st.getProperty("preset",0));autoPlay=(bool)st.getProperty("auto",false);alive=(bool)st.getProperty("alive",false);uiScale=(float)st.getProperty("uiScale",.40f);transformCount=(int)st.getProperty("core",0);if(transformCount>0)applyCore(false);
  locks=StringArray::fromTokens(st.getProperty("locks","").toString(),"|","");const auto path=st.getProperty("shot","").toString();if(File::isAbsolutePath(path))loadOneShot(File(path));}}
AudioProcessorEditor*GodParticleProcessor::createEditor(){return new GodParticleEditor(*this);}
AudioProcessor*JUCE_CALLTYPE createPluginFilter(){return new GodParticleProcessor();}
