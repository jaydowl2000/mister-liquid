#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace MisterLiquid;

// Parameter ids: <name>L / <name>R. Order matches the FXB columns for patch loading.
static const char* const kIds[12] = { "ioR", "ioL", "splashR", "splashL", "rippleR", "rippleL",
                                      "speedR", "speedL", "waveR", "waveL", "reverbR", "reverbL" };

juce::AudioProcessorValueTreeState::ParameterLayout MisterLiquidProcessor::createLayout() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    for (const char* side : { "L", "R" }) {
        String s(side), name = s == "L" ? "Left " : "Right ";
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{ "splash" + s, 1 }, name + "Splash",   NormalisableRange<float>(0.0f, 10.0f, 0.01f), 0.0f));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{ "ripple" + s, 1 }, name + "Ripple",   NormalisableRange<float>(-5.0f, 5.0f, 0.01f), 0.0f));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{ "speed" + s, 1 },  name + "Viscosity", NormalisableRange<float>(0.0f, 10.0f, 0.01f), 1.0f));
        l.add(std::make_unique<AudioParameterChoice>(ParameterID{ "wave" + s, 1 },  name + "Wave",
              StringArray{ "Sine", "Triangle", "Saw up", "Saw down", "Square", "Smooth random", "Sample & hold", "Inv. triangle" }, 0));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{ "reverb" + s, 1 }, name + "Reverb",   NormalisableRange<float>(0.0f, 10.0f, 0.01f), 0.0f));
        l.add(std::make_unique<AudioParameterBool>(ParameterID{ "io" + s, 1 },      name + "Reverb On", false));
    }
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{ "mix", 1 }, "Dry/Wet", NormalisableRange<float>(0.0f, 100.0f, 0.1f), 50.0f));
    return l;
}

MisterLiquidProcessor::MisterLiquidProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STATE", createLayout()) {}

bool MisterLiquidProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainInputChannelSet() == juce::AudioChannelSet::stereo();
}

void MisterLiquidProcessor::prepareToPlay(double sr, int) { dsp.prepare((float)sr); }

void MisterLiquidProcessor::processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    Params p;
    for (int c = 0; c < 2; ++c) {
        const char* s = c == 0 ? "L" : "R";
        auto id = [&](const char* n) { return juce::String(n) + s; };
        p.ch[c].splash = apvts.getRawParameterValue(id("splash"))->load();
        p.ch[c].ripple = apvts.getRawParameterValue(id("ripple"))->load();
        p.ch[c].visc   = apvts.getRawParameterValue(id("speed"))->load();
        p.ch[c].type   = (int)apvts.getRawParameterValue(id("wave"))->load();
        p.ch[c].rev    = apvts.getRawParameterValue(id("reverb"))->load();
        p.ch[c].io     = apvts.getRawParameterValue(id("io"))->load() > 0.5f;
    }
    p.mix = apvts.getRawParameterValue("mix")->load();
    dsp.setParams(p);
    if (buf.getNumChannels() < 2) return;
    float* l = buf.getWritePointer(0); float* r = buf.getWritePointer(1);
    dsp.process(l, r, l, r, buf.getNumSamples());  // sample-by-sample, safe in place
}

const juce::String MisterLiquidProcessor::getProgramName(int i) {
    return (i >= 0 && i < kNumPatches) ? juce::String(juce::CharPointer_UTF8(kPatchNames[i])) : juce::String();
}

void MisterLiquidProcessor::setCurrentProgram(int index) {
    if (index < 0 || index >= kNumPatches) return;
    currentProgram = index;
    const float* v = kPatchValues[index];
    auto set = [&](const char* id, float real) {
        if (auto* prm = apvts.getParameter(id)) prm->setValueNotifyingHost(prm->convertTo0to1(real));
    };
    for (int i = 0; i < 12; ++i) set(kIds[i], v[i]);
}

void MisterLiquidProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto state = apvts.copyState();
    state.setProperty("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void MisterLiquidProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType())) {
            auto st = juce::ValueTree::fromXml(*xml);
            currentProgram = juce::jlimit(0, kNumPatches - 1, (int)st.getProperty("program", 0));
            apvts.replaceState(st);
        }
}

juce::AudioProcessorEditor* MisterLiquidProcessor::createEditor() { return new MisterLiquidEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MisterLiquidProcessor(); }
