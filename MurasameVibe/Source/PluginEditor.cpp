#include "PluginEditor.h"

namespace
{
    const juce::Colour accent { 0xffb084ff };
}

void VibeLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float startAngle, float endAngle,
                                        juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (8.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    // glow
    juce::ColourGradient glow (accent.withAlpha (0.10f + 0.45f * sliderPos), centre.x, centre.y,
                               accent.withAlpha (0.0f), centre.x, centre.y - radius * 1.5f, true);
    g.setGradientFill (glow);
    g.fillEllipse (centre.x - radius * 1.5f, centre.y - radius * 1.5f, radius * 3.0f, radius * 3.0f);

    // body
    g.setColour (juce::Colour (0xdd0b0b12));
    g.fillEllipse (centre.x - radius * 0.78f, centre.y - radius * 0.78f, radius * 1.56f, radius * 1.56f);

    // track
    const float arcRadius = radius * 0.92f;
    const float thickness = juce::jmax (3.0f, radius * 0.07f);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.strokePath (track, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value arc
    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
    g.setColour (accent);
    g.strokePath (value, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // pointer
    juce::Path pointer;
    pointer.addRoundedRectangle (-2.0f, -radius * 0.70f, 4.0f, radius * 0.30f, 2.0f);
    g.setColour (juce::Colours::white);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

MurasameVibeEditor::MurasameVibeEditor (MurasameVibeProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setSize (440, 560);

    auto setup = [this] (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                               juce::MathConstants<float>::pi * 2.75f, true);
        s.setLookAndFeel (&laf);
        s.onValueChange = [this] { repaint(); };
        addAndMakeVisible (s);
    };

    setup (vibeSlider);
    setup (airSlider);
    setup (spaceSlider);

    vibeAttachment  = std::make_unique<Attachment> (processor.apvts, "vibe",  vibeSlider);
    airAttachment   = std::make_unique<Attachment> (processor.apvts, "air",   airSlider);
    spaceAttachment = std::make_unique<Attachment> (processor.apvts, "space", spaceSlider);

    photoButton.onClick = [this] { choosePhoto(); };
    addAndMakeVisible (photoButton);

    loadSavedPhoto();
}

MurasameVibeEditor::~MurasameVibeEditor()
{
    vibeSlider.setLookAndFeel (nullptr);
    airSlider.setLookAndFeel (nullptr);
    spaceSlider.setLookAndFeel (nullptr);
}

juce::File MurasameVibeEditor::getPhotoFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("MurasameVibe")
               .getChildFile ("photo.png");
}

void MurasameVibeEditor::loadSavedPhoto()
{
    auto file = getPhotoFile();

    if (file.existsAsFile())
    {
        auto img = juce::ImageFileFormat::loadFrom (file);

        if (img.isValid())
            photo = img;
    }
}

void MurasameVibeEditor::choosePhoto()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a photo", juce::File(), "*.png;*.jpg;*.jpeg");

    juce::Component::SafePointer<MurasameVibeEditor> safeThis (this);

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safeThis] (const juce::FileChooser& fc)
                          {
                              if (safeThis == nullptr)
                                  return;

                              auto file = fc.getResult();

                              if (! file.existsAsFile())
                                  return;

                              auto img = juce::ImageFileFormat::loadFrom (file);

                              if (! img.isValid())
                                  return;

                              safeThis->photo = img;

                              auto dest = getPhotoFile();
                              dest.getParentDirectory().createDirectory();
                              dest.deleteFile();

                              juce::FileOutputStream stream (dest);

                              if (stream.openedOk())
                              {
                                  juce::PNGImageFormat png;
                                  png.writeImageToStream (img, stream);
                              }

                              safeThis->repaint();
                          });
}

void MurasameVibeEditor::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const float v = (float) vibeSlider.getValue();

    g.fillAll (juce::Colour (0xff08080d));

    if (photo.isValid())
    {
        g.drawImage (photo, bounds, juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
    }
    else
    {
        juce::ColourGradient bg (juce::Colour (0xff25103f), 0.0f, 0.0f,
                                 juce::Colour (0xff05050a), 0.0f, bounds.getBottom(), false);
        g.setGradientFill (bg);
        g.fillRect (bounds);

        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.setFont (14.0f);
        g.drawText ("Press PHOTO to add a picture", bounds.withTrimmedBottom (300.0f).withTrimmedTop (60.0f),
                    juce::Justification::centred);
    }

    // darken for readability
    juce::ColourGradient shade (juce::Colours::black.withAlpha (0.25f), 0.0f, 0.0f,
                                juce::Colours::black.withAlpha (0.75f), 0.0f, bounds.getBottom(), false);
    g.setGradientFill (shade);
    g.fillRect (bounds);

    // glow that follows the Vibe knob
    juce::ColourGradient aura (accent.withAlpha (0.05f + 0.35f * v), bounds.getCentreX(), 280.0f,
                               accent.withAlpha (0.0f), bounds.getCentreX(), 280.0f - 260.0f, true);
    g.setGradientFill (aura);
    g.fillRect (bounds);

    // frame
    g.setColour (accent.withAlpha (0.3f + 0.6f * v));
    g.drawRoundedRectangle (bounds.reduced (2.0f), 8.0f, 2.0f);

    // title and labels
    g.setColour (juce::Colours::white);
    g.setFont (22.0f);
    g.drawText ("MURASAME VIBE", 0, 12, getWidth(), 30, juce::Justification::centred);

    g.setFont (13.0f);
    g.setColour (juce::Colours::white.withAlpha (0.85f));
    g.drawText ("VIBE",  vibeSlider.getBounds().withY (vibeSlider.getBottom() - 6).withHeight (20),
                juce::Justification::centred);
    g.drawText ("AIR",   airSlider.getBounds().withY (airSlider.getBottom()).withHeight (20),
                juce::Justification::centred);
    g.drawText ("SPACE", spaceSlider.getBounds().withY (spaceSlider.getBottom()).withHeight (20),
                juce::Justification::centred);
}

void MurasameVibeEditor::resized()
{
    photoButton.setBounds (12, 12, 64, 24);

    vibeSlider.setBounds (getWidth() / 2 - 100, 180, 200, 200);
    airSlider.setBounds (50, 430, 100, 100);
    spaceSlider.setBounds (getWidth() - 150, 430, 100, 100);
}
