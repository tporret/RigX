#include "RigSerializer.h"

namespace rigx
{
static_assert(std::atomic<uint64_t>::is_always_lock_free && std::atomic<float>::is_always_lock_free);
struct MidiLearnEngine::Table
{
    struct Entry
    {
        int type=0, channel=0, number=0;
        bool momentary=false, invert=false, down=false;
        std::function<void(int,int)> button;
        std::function<float()> read;
        std::function<void(float)> write;
        juce::SmoothedValue<float> smooth;
        bool moving=false, external=false, initialized=false;
    };
    std::array<Entry,limit> rows;
    size_t count=0;
};

MidiLearnEngine::MidiLearnEngine(GraphEngine& g): graph(g),tables(new Table[3]) {}
MidiLearnEngine::~MidiLearnEngine() { stopTimer(); }

juce::String MidiLearnEngine::parameter(GraphEngine& g,size_t i,const juce::String& id)
{
    if(auto* s=g.getSlot(i))
    {
        if(s->type==BuiltInType::looper) return "loop/"+id;
        return "param/"+juce::String(int(i))+"/"+juce::String(int(s->type))+"/"+s->pluginId+"/"+id;
    }
    return {};
}
const MidiLearnEngine::Map* MidiLearnEngine::find(const juce::String& t) const
{
    for(auto& m:maps) if(m.target==t) return &m;
    return nullptr;
}
static bool legal(const MidiLearnEngine::Map& m)
{
    return m.target.isNotEmpty() && m.target.length()<=1024 && m.channel>=0 && m.channel<=16
        && m.number>=0 && m.number<128 && (m.type==176 || m.type==192 || m.type==144);
}
bool MidiLearnEngine::bind(Map m)
{
    if(!legal(m)) return false;
    for(auto& old:maps) if(old.target==m.target) { old=m; refresh(); return true; }
    if(maps.size()>=limit) return false;
    maps.push_back(m);
    refresh();
    return true;
}
void MidiLearnEngine::remove(const juce::String& t)
{
    std::erase_if(maps,[&](auto& m){return m.target==t;});
    refresh();
}
bool MidiLearnEngine::commit(const juce::String& t,bool omni)
{
    auto v=capture.exchange(0);
    return v>1 && bind({t,int(v>>16),omni?0:int(v>>8&255),int(v&127)});
}
juce::var MidiLearnEngine::snapshot() const
{
    juce::Array<juce::var> a;
    for(auto& m:maps)
    {
        auto* o=new juce::DynamicObject;
        o->setProperty("target",m.target);
        o->setProperty("type",m.type);
        o->setProperty("channel",m.channel);
        o->setProperty("number",m.number);
        o->setProperty("invert",m.invert);
        o->setProperty("momentary",m.momentary);
        a.add(juce::var(o));
    }
    return a;
}
static MidiLearnEngine::Map decode(const juce::var& v)
{
    return {v["target"].toString(),int(v["type"]),int(v["channel"]),int(v["number"]),
            bool(v["invert"]),bool(v["momentary"])};
}
bool MidiLearnEngine::valid(const juce::var& a)
{
    if(!a.isArray() || a.size()>int(limit)) return false;
    juce::StringArray seen;
    for(auto& v:*a.getArray())
    {
        if(!v["target"].isString() || !v["type"].isInt() || !v["channel"].isInt()
           || !v["number"].isInt() || !v["invert"].isBool() || !v["momentary"].isBool()
           || !legal(decode(v)) || seen.contains(v["target"].toString())) return false;
        seen.add(v["target"].toString());
    }
    return true;
}
void MidiLearnEngine::restore(const juce::var& a)
{
    maps.clear();
    if(valid(a)) for(auto& v:*a.getArray()) maps.push_back(decode(v));
    refresh();
}

// Only the message thread resolves strings, builds closures or touches plug-in objects.
// Producer owns back, audio owns front, and the third table changes hands atomically.
void MidiLearnEngine::refresh()
{
    auto& table=tables[back];
    table.count=0;
    ++generation;
    for(auto& fn:hosted) fn={};
    auto& loop=graph.looper;
    using Action=PreAmpLooper::Action;
    for(auto& m:maps)
    {
        auto index=table.count++;
        auto& r=table.rows[index];
        r={};
        r.type=m.type; r.channel=m.channel; r.number=m.number;
        r.invert=m.invert; r.momentary=m.momentary;
        auto flag=[&](std::atomic<bool>& f) {
            r.button=[&f](int v,int){ f=v<0?!f.load():bool(v); };
        };
        auto defer=[&](std::atomic<int>& f) {
            r.button=[&f](int v,int){
                if(v>=0) f=v+2;
                else f.fetch_xor(1);
            };
        };
        auto t=m.target;
        if(t=="mute") flag(muted);
        else if(t=="master") defer(master);
        else if(t=="tuner") defer(tuner);
        else if(t=="snap") defer(snap);
        else if(t=="jam") flag(graph.jam.playing);
        else if(t=="bar") flag(loop.quantize);
        else if(t=="tap") r.button=[this](int v,int offset){
            if(v==0) return;
            auto now=clock+offset;
            if(lastTap>=0 && now-lastTap>=rate*.2 && now-lastTap<=rate*2)
                graph.jam.settings[JamEngine::Bpm]=juce::roundToInt(60*rate/double(now-lastTap));
            lastTap=now;
        };
        else if(t.startsWith("track/") || t=="clearAll")
        {
            auto n=t.fromFirstOccurrenceOf("/",false,false).getIntValue();
            if(n<0 || n>3) continue;
            if(t.endsWith("/mute")) flag(loop.channels[size_t(n)].mute);
            else
            {
                auto a=t=="clearAll"?Action::ClearAll:t.endsWith("/rec")?Action::Record:
                    t.endsWith("/play")?Action::PlayPause:t.endsWith("/dub")?Action::Overdub:Action::Clear;
                if(a==Action::Clear && !t.endsWith("/clear")) continue;
                r.button=[&loop,n,a](int v,int){ 
                    if(!v || !loop.isActive()) return;
                    auto state=loop.channels[size_t(n)].state.load();
                    if(a==Action::Record && state!=PreAmpLooper::State::Empty && state!=PreAmpLooper::State::Recording) return;
                    loop.sendMidi(size_t(n),a);
                };
            }
        }
        else
        {
            for(size_t i=0;i<graph.getSlots().size();++i)
            {
                auto& slot=graph.getSlots()[i];
                if(!slot.occupied) continue;
                if(t=="bypass/"+juce::String(int(i)))
                {
                    auto& f=graph.bypassFlags[i];
                    r.button=[&f,&loop,isLoop=slot.type==BuiltInType::looper](int v,int){
                        f=v<0?!f.load():bool(v);
                        if(isLoop) loop.setActive(!f.load());
                    };
                    break;
                }
                auto prefix=parameter(graph,i,"");
                if(prefix.isEmpty() || !t.startsWith(prefix)) continue;
                auto* fx=graph.hostedEffect(i);
                for(auto& b:RigSerializer::bindings(graph,i,slot.type,fx))
                {
                    if(prefix+b.id!=t || !b.write || (b.type!="knob" && b.type!="slider")) continue;
                    if(!fx) { r.read=b.read; r.write=b.write; }
                    else
                    {
                        hosted[index]=b.write;
                        r.external=true;
                        r.read=[initial=b.read()]{return initial;};
                        r.write=[this,index,g=generation](float value){
                            mailbox[index]=(uint64_t(g)<<32)|uint32_t(1+juce::roundToInt(value*65535));
                        };
                    }
                    break;
                }
                break;
            }
        }
    }
    back=middle.exchange(back|4)&3;
    if(!maps.empty()) startTimerHz(60);
    else stopTimer();
}
void MidiLearnEngine::prepare(double sr)
{
    rate=sr; clock=0; lastTap=-1;
    gain.reset(sr,.005);
    gain.setCurrentAndTargetValue(muted?0.f:1.f);
}
void MidiLearnEngine::event(int type,int channel,int number,int value,int offset) noexcept
{
    activity=true;
    unsigned waiting=1;
    if((type!=144 || value>0) && capture.compare_exchange_strong(waiting,unsigned(type<<16|channel<<8|number))) return;
    auto& table=tables[front];
    for(size_t i=0;i<table.count;++i)
    {
        auto& r=table.rows[i];
        if(type!=r.type || number!=r.number || (r.channel && r.channel!=channel)) continue;
        bool high=type==144?value>0:value>=64;
        if(r.write)
        {
            if(!r.moving) {
                r.smooth.reset(rate,.02);
                if(!r.external || !r.initialized) r.smooth.setCurrentAndTargetValue(r.read());
                r.initialized=true;
            }
            r.smooth.setTargetValue(float(r.invert?127-value:value)/127.f);
            r.moving=true;
        }
        else if(r.button)
        {
            if(r.momentary && type!=192) r.button(int(high!=r.invert),offset);
            else if(type==192 || (high && !r.down)) r.button(-1,offset);
            r.down=high;
        }
    }
}
bool MidiLearnEngine::beginBlock() noexcept
{
    if(middle.load()&4) front=middle.exchange(front)&3;
    if(auto pc=hostProgram.exchange(-1);pc>=0) event(192,1,pc,127,0);
    return ramping;
}
void MidiLearnEngine::process(juce::MidiBufferIterator& it,juce::MidiBufferIterator end,
                              int start,juce::AudioBuffer<float>& audio) noexcept
{
    const int n=audio.getNumSamples();
    // Apply the old mute envelope up to each edge without splitting the graph.
    bool isMuted=muted.load();
    int cursor=0;
    auto applyUntil=[&](int stop) {
        if(stop<=cursor) return;
        gain.setTargetValue(isMuted?0.f:1.f);
        if(gain.isSmoothing() || isMuted) {
            juce::AudioBuffer<float> span(audio.getArrayOfWritePointers(),audio.getNumChannels(),
                                          cursor,stop-cursor);
            gain.applyGain(span,stop-cursor);
        }
        cursor=stop;
    };
    while(it!=end && (*it).samplePosition<start+n)
    {
        auto m=*it;
        ++it;
        int offset=std::max(0,m.samplePosition-start);
        if(m.numBytes<2) continue;
        int type=m.data[0]&240, ch=1+(m.data[0]&15);
        if(type==192) event(type,ch,m.data[1],127,offset);
        else if(m.numBytes>=3 && (type==176 || type==144 || type==128))
            event(type==128?144:type,ch,m.data[1],type==128?0:m.data[2],offset);
        if(const bool next=muted.load(); next!=isMuted) {
            applyUntil(offset);
            isMuted=next;
        }
    }
    ramping=false;
    clock+=n;
    auto& table=tables[front];
    for(size_t i=0;i<table.count;++i)
    {
        auto& r=table.rows[i];
        if(!r.moving) continue;
        r.write(r.smooth.skip(n));
        r.moving=r.smooth.isSmoothing();
        ramping|=r.moving;
    }
    applyUntil(n);
}

juce::Result MidiLearnEngine::swapSnapshot()
{
    auto current=RigSerializer::snapshot(graph);
    if(auto* o=alternate.getDynamicObject())
    {
        o->setProperty("midi",snapshot());
        auto result=RigSerializer::restore(alternate,graph);
        if(result.failed()) return result;
    }
    alternate=current;
    sideB=!sideB;
    return juce::Result::ok();
}
void MidiLearnEngine::timerCallback()
{
    for(size_t i=0;i<maps.size();++i)
        if(auto v=mailbox[i].exchange(0); v && uint32_t(v>>32)==generation && hosted[i])
            hosted[i](float(uint32_t(v)-1)/65535.f);
    if(int v=master.exchange(0)) graph.setMasterEnabled(v==1?!graph.masterEnabled():v==3);
    if(int v=tuner.exchange(0);v && onTuner) onTuner(v);
    if(int v=snap.exchange(0);v && (v==1 || sideB!=(v==3)))
    {
        if(onSnap) onSnap(); else swapSnapshot();
    }
}
}
