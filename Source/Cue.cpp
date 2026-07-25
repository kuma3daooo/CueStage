#include "Cue.h"
#include "Utf8Text.h"

Cue::Cue()
    : id(juce::Uuid().toString()),
      cueNumber("1"),
      name(utf8Text("新規キュー")),
      colorLabel(juce::Colours::grey),
      gainDecibels(0.0),
      fadeInSeconds(0.0),
      fadeOutSeconds(0.0),
      loopEnabled(false),
      waitSeconds(0.0),
      autoAdvanceEnabled(true)
{
}

juce::var Cue::toVar() const
{
    auto* obj = new juce::DynamicObject();

    obj->setProperty("id", id);
    obj->setProperty("cueNumber", cueNumber);
    obj->setProperty("name", name);
    obj->setProperty("colorArgb", static_cast<int>(colorLabel.getARGB()));
    obj->setProperty("filePath", audioFile.getFullPathName());
    obj->setProperty("gainDecibels", gainDecibels);
    obj->setProperty("fadeInSeconds", fadeInSeconds);
    obj->setProperty("fadeOutSeconds", fadeOutSeconds);
    obj->setProperty("loopEnabled", loopEnabled);
    obj->setProperty("waitSeconds", waitSeconds);
    obj->setProperty("autoAdvanceEnabled", autoAdvanceEnabled);

    return juce::var(obj);
}

Cue Cue::fromVar(const juce::var& sourceVar)
{
    Cue cue;

    cue.id = sourceVar.getProperty("id", cue.id).toString();
    cue.cueNumber = sourceVar.getProperty("cueNumber", cue.cueNumber).toString();
    cue.name = sourceVar.getProperty("name", cue.name).toString();

    auto colorArgb = static_cast<juce::uint32>(static_cast<int>(
        sourceVar.getProperty("colorArgb", static_cast<int>(cue.colorLabel.getARGB()))));
    cue.colorLabel = juce::Colour(colorArgb);

    cue.audioFile = juce::File(sourceVar.getProperty("filePath", juce::String()).toString());
    cue.gainDecibels = static_cast<double>(sourceVar.getProperty("gainDecibels", cue.gainDecibels));
    cue.fadeInSeconds = static_cast<double>(sourceVar.getProperty("fadeInSeconds", cue.fadeInSeconds));
    cue.fadeOutSeconds = static_cast<double>(sourceVar.getProperty("fadeOutSeconds", cue.fadeOutSeconds));
    cue.loopEnabled = static_cast<bool>(sourceVar.getProperty("loopEnabled", cue.loopEnabled));
    cue.waitSeconds = static_cast<double>(sourceVar.getProperty("waitSeconds", cue.waitSeconds));
    cue.autoAdvanceEnabled = static_cast<bool>(sourceVar.getProperty("autoAdvanceEnabled", cue.autoAdvanceEnabled));

    return cue;
}
