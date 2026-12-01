#pragma once

#include "PluginProcessor.h"

class VibeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider& slider) override;
};

class MurasameVibeEditor : public juce::AudioProcessorEditor
{
public:
    explicit MurasameVibeEditor (MurasameVibeProcessor&);
    ~MurasameVibeEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static juce::File getPhotoFile();
    void loadSavedPhoto();
    void choosePhoto();

    MurasameVibeProcessor& processor;

    VibeLookAndFeel laf;
    juce::Slider vibeSlider, airSlider, spaceSlider;
    juce::TextButton photoButton { "PHOTO" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Image photo;

    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Attachment> vibeAttachment, airAttachment, spaceAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MurasameVibeEditor)
};
