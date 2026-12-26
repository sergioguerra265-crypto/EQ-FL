#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "DSP.h"
#include "Presets.h"
using namespace juce;
static const Colour neon(0xff39ff14), panel(0xff041004), ink(0xffe6e8f0);
static const float dF[NB] = {20,100,1000,5000,18000,30,18000,300};
static const int dT[NB] = {LowShelf,Bell,Bell,Bell,HighShelf,LowCut,HighCut,Bell};
static String id(const char* p, int i) { return p + String(i); }

static AudioProcessorValueTreeState::ParameterLayout layout() {
    AudioProcessorValueTreeState::ParameterLayout l;
    auto range = [](float a, float b, float mid) { NormalisableRange<float> r(a, b); r.setSkewForCentre(mid); return r; };
    for (int i = 0; i < NB; ++i) {
        auto n = "Banda " + String(i + 1) + " ";
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{id("f", i),1}, n + "Freq", range(20, 20000, 632), dF[i]),
              std::make_unique<AudioParameterFloat>(ParameterID{id("g", i),1}, n + "Gain", NormalisableRange<float>(-12, 12, 0.1f), 0.0f),
              std::make_unique<AudioParameterFloat>(ParameterID{id("q", i),1}, n + "Q", range(0.1f, 18, 1), i < 5 ? 1.0f : 0.707f),
              std::make_unique<AudioParameterChoice>(ParameterID{id("t", i),1}, n + "Tipo",
                  StringArray{"Low Cut","High Cut","Low Shelf","High Shelf","Band Pass","Bell"}, dT[i]),
              std::make_unique<AudioParameterBool>(ParameterID{id("on", i),1}, n + "Activa", i < 5));
    }
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{"mix",1}, "Mix", 0.0f, 100.0f, 100.0f));
    return l;
}

struct Proc : AudioProcessor {
    UndoManager undo;
    AudioProcessorValueTreeState state{*this, &undo, "EQFL", layout()};
    std::atomic<float>* p[NB][5]; std::atomic<float>* mixP;
    Band bands[NB]; SmoothedValue<double> mix;
    std::atomic<float> inPk{0}, outPk{0};
    AbstractFifo fifo{8192}; float ring[8192]{};
    double sr = 44100, smooth = 0.01;
    ValueTree slot[2]; int ab = 0; String preset{"Default"};

    Proc() : AudioProcessor(BusesProperties().withInput("In", AudioChannelSet::stereo()).withOutput("Out", AudioChannelSet::stereo())) {
        const char* k[] = {"f","g","q","t","on"};
        for (int i = 0; i < NB; ++i) for (int j = 0; j < 5; ++j) p[i][j] = state.getRawParameterValue(id(k[j], i));
        mixP = state.getRawParameterValue("mix");
    }
    Coef coef(int i) const { return Coef::make((int) p[i][3]->load(), p[i][0]->load(), p[i][1]->load(), p[i][2]->load(), p[i][4]->load() > 0.5f, sr); }
    void prepareToPlay(double s, int) override {
        sr = s; smooth = 1 - std::exp(-1.0 / (0.01 * s));
        for (int i = 0; i < NB; ++i) { bands[i].tgt = coef(i); bands[i].reset(); }
        mix.reset(s, 0.02); mix.setCurrentAndTargetValue(mixP->load() / 100.0);
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        auto o = l.getMainOutputChannelSet();
        return o == l.getMainInputChannelSet() && (o == AudioChannelSet::mono() || o == AudioChannelSet::stereo());
    }
    void processBlock(AudioBuffer<float>& b, MidiBuffer&) override {
        ScopedNoDenormals nd;
        const int n = b.getNumSamples(), ch = jmin(2, b.getNumChannels());
        inPk = b.getMagnitude(0, n);
        for (int i = 0; i < NB; ++i) bands[i].tgt = coef(i);
        mix.setTargetValue(mixP->load() / 100.0);
        auto* d = b.getArrayOfWritePointers();
        for (int s = 0; s < n; ++s) {
            double x[2]{}, dry[2]{};
            for (int c = 0; c < ch; ++c) x[c] = dry[c] = d[c][s];
            for (auto& band : bands) band.tick(x, ch, smooth);
            const double m = mix.getNextValue();
            for (int c = 0; c < ch; ++c) d[c][s] = (float) (dry[c] + m * (x[c] - dry[c]));
        }
        outPk = b.getMagnitude(0, n);
        const auto w = fifo.write(n);
        int s = 0;
        w.forEach([&](int i) { ring[i] = d[0][s++]; });
    }
    void set(const String& pid, float v) {
        auto* q = state.getParameter(pid);
        q->setValueNotifyingHost(q->convertTo0to1(v));
    }
    void loadFactory(const Preset& pr) {
        undo.beginNewTransaction();
        for (auto* q : getParameters()) q->setValueNotifyingHost(q->getDefaultValue());
        for (int i = 0; i < 5; ++i) set(id("g", i), pr.g[i]);
        if (pr.hp > 0) { set("f5", pr.hp); set("on5", 1); }
        if (pr.mud != 0) { set("g7", pr.mud); set("on7", 1); }
        preset = pr.name;
    }
    static File folder() { return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("EQ FL/Presets"); }
    ValueTree snapshot() { auto t = state.copyState(); t.setProperty("preset", preset, nullptr); return t; }
    void restore(const ValueTree& t) {
        if (!t.hasType(state.state.getType())) return;
        preset = t.getProperty("preset", "Default").toString();
        state.replaceState(t.createCopy());
    }
    void getStateInformation(MemoryBlock& m) override { if (auto x = snapshot().createXml()) copyXmlToBinary(*x, m); }
    void setStateInformation(const void* d, int n) override { if (auto x = getXmlFromBinary(d, n)) restore(ValueTree::fromXml(*x)); }
    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const String getName() const override { return "EQ FL"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int, const String&) override {}
};
#include "Editor.h"
AudioProcessorEditor* Proc::createEditor() { return new Editor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Proc(); }
