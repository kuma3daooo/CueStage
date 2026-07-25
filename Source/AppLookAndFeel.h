#pragma once

#include <JuceHeader.h>

// QLabを意識したダークテーマの外観
class AppLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AppLookAndFeel()
    {
        setColourScheme(juce::LookAndFeel_V4::getDarkColourScheme());
    }
};
