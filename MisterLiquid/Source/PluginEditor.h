#pragma once
#include "PluginProcessor.h"

class MisterLiquidEditor : public juce::AudioProcessorEditor {
public:
    explicit MisterLiquidEditor(MisterLiquidProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    struct Column {
        juce::Slider splash, ripple, speed, reverb;
        juce::ComboBox wave; juce::ToggleButton on { "Reverb" };
        juce::Label title;
        std::unique_ptr<SA> aSplash, aRipple, aSpeed, aReverb; std::unique_ptr<CA> aWave; std::unique_ptr<BA> aOn;
    };
    void setupColumn(Column&, const juce::String& side);
    MisterLiquidProcessor& proc;
    juce::Image background;
    juce::ComboBox patchBox;
    juce::Slider mixSlider;
    std::unique_ptr<SA> aMix;
    Column left, right;
    juce::Label labels[4];
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MisterLiquidEditor)
};
