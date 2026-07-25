#include "WaveformDisplay.h"
#include "Utf8Text.h"

WaveformDisplay::WaveformDisplay(juce::AudioFormatManager& formatManagerToUse)
    : thumbnailCache(32),
      thumbnail(512, formatManagerToUse, thumbnailCache)
{
    thumbnail.addChangeListener(this);
}

WaveformDisplay::~WaveformDisplay()
{
    thumbnail.removeChangeListener(this);
}

void WaveformDisplay::setAudioFile(const juce::File& file)
{
    if (file.existsAsFile())
        thumbnail.setSource(new juce::FileInputSource(file));
    else
        thumbnail.clear();

    repaint();
}

void WaveformDisplay::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff1c1c1c));

    auto bounds = getLocalBounds().reduced(2);

    if (thumbnail.getTotalLength() > 0.0)
    {
        g.setColour(juce::Colours::orange);
        thumbnail.drawChannels(g, bounds, 0.0, thumbnail.getTotalLength(), 1.0f);
    }
    else
    {
        g.setColour(juce::Colours::grey);
        g.drawText(utf8Text("波形なし"), bounds, juce::Justification::centred);
    }

    g.setColour(juce::Colours::darkgrey);
    g.drawRect(getLocalBounds(), 1);
}

void WaveformDisplay::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    juce::ignoreUnused(source);
    repaint();
}
