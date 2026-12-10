#include "PluginEditor.h"
#include <BinaryData.h>

void MisterLiquidEditor::setupColumn(Column& c, const juce::String& side) {
    auto knob = [this](juce::Slider& s) {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 16);
        addAndMakeVisible(s);
    };
    for (auto* s : { &c.splash, &c.ripple, &c.speed, &c.reverb }) knob(*s);
    c.title.setText(side == "L" ? "LEFT" : "RIGHT", juce::dontSendNotification);
    c.title.setJustificationType(juce::Justification::centred);
    c.title.setColour(juce::Label::textColourId, juce::Colours::lightblue);
    addAndMakeVisible(c.title); addAndMakeVisible(c.wave); addAndMakeVisible(c.on);
    c.wave.addItemList(juce::StringArray{ "Sine", "Triangle", "Saw up", "Saw down", "Square", "Smooth random", "Sample & hold", "Inv. triangle" }, 1);
    auto& v = proc.apvts;
    c.aSplash = std::make_unique<SA>(v, "splash" + side, c.splash);
    c.aRipple = std::make_unique<SA>(v, "ripple" + side, c.ripple);
    c.aSpeed  = std::make_unique<SA>(v, "speed" + side, c.speed);
    c.aReverb = std::make_unique<SA>(v, "reverb" + side, c.reverb);
    c.aWave   = std::make_unique<CA>(v, "wave" + side, c.wave);
    c.aOn     = std::make_unique<BA>(v, "io" + side, c.on);
}

MisterLiquidEditor::MisterLiquidEditor(MisterLiquidProcessor& p) : AudioProcessorEditor(&p), proc(p) {
    background = juce::ImageCache::getFromMemory(BinaryData::background_png, BinaryData::background_pngSize);
    for (int i = 0; i < MisterLiquid::kNumPatches; ++i)
        patchBox.addItem(juce::String(i + 1) + "  " + p.getProgramName(i), i + 1);
    patchBox.setSelectedId(p.getCurrentProgram() + 1, juce::dontSendNotification);
    patchBox.onChange = [this] { proc.setCurrentProgram(patchBox.getSelectedId() - 1); };
    addAndMakeVisible(patchBox);
    mixSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    mixSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 90, 20);
    mixSlider.setTextValueSuffix(" % wet");
    addAndMakeVisible(mixSlider);
    aMix = std::make_unique<SA>(proc.apvts, "mix", mixSlider);
    setupColumn(left, "L"); setupColumn(right, "R");
    const char* names[4] = { "Splash", "Ripple", "Viscosity", "Reverb" };
    for (int i = 0; i < 4; ++i) { labels[i].setText(names[i], juce::dontSendNotification); labels[i].setJustificationType(juce::Justification::centredRight); addAndMakeVisible(labels[i]); }
    setSize(268 + 440, 408);
}

void MisterLiquidEditor::paint(juce::Graphics& g) {
    g.fillAll(juce::Colours::black);
    if (background.isValid()) g.drawImage(background, 0, 0, 268, 408, 0, 0, background.getWidth(), background.getHeight());
}

void MisterLiquidEditor::resized() {
    auto r = getLocalBounds().withTrimmedLeft(268).reduced(10);
    patchBox.setBounds(r.removeFromTop(26)); r.removeFromTop(4);
    mixSlider.setBounds(r.removeFromTop(24)); r.removeFromTop(6);
    auto labelCol = r.removeFromLeft(70);
    auto doCol = [&](Column& c, juce::Rectangle<int> a) {
        c.title.setBounds(a.removeFromTop(20));
        c.wave.setBounds(a.removeFromTop(24).reduced(4, 0));
        int h = a.getHeight() - 28 - 4;
        auto cell = [&](juce::Slider& s, int row) { s.setBounds(a.getX(), a.getY() + row * (h / 4), a.getWidth(), h / 4); };
        cell(c.splash, 0); cell(c.ripple, 1); cell(c.speed, 2); cell(c.reverb, 3);
        c.on.setBounds(a.getX() + 4, a.getBottom() - 26, a.getWidth() - 8, 24);
    };
    auto colW = r.getWidth() / 2;
    doCol(left, r.removeFromLeft(colW)); doCol(right, r);
    int top = left.splash.getY(), h = left.splash.getHeight();
    for (int i = 0; i < 4; ++i) labels[i].setBounds(labelCol.getX(), top + i * h, labelCol.getWidth(), h / 2);
}
