#include "CueList.h"
#include "Utf8Text.h"

CueList::CueList() = default;

int CueList::getNumCues() const
{
    return cues.size();
}

Cue& CueList::getCue(int index)
{
    jassert(juce::isPositiveAndBelow(index, cues.size()));
    return cues.getReference(index);
}

const Cue& CueList::getCue(int index) const
{
    jassert(juce::isPositiveAndBelow(index, cues.size()));
    return cues.getReference(index);
}

Cue* CueList::findCueById(const juce::String& cueId)
{
    return const_cast<Cue*>(static_cast<const CueList*>(this)->findCueById(cueId));
}

const Cue* CueList::findCueById(const juce::String& cueId) const
{
    for (const auto& cue : cues)
        if (cue.id == cueId)
            return &cue;

    return nullptr;
}

int CueList::addCue(const Cue& cue, int insertIndex)
{
    if (insertIndex < 0 || insertIndex > cues.size())
    {
        cues.add(cue);
        return cues.size() - 1;
    }

    cues.insert(insertIndex, cue);
    return insertIndex;
}

void CueList::removeCue(int index)
{
    if (!juce::isPositiveAndBelow(index, cues.size()))
    {
        juce::Logger::writeToLog(
            utf8Text("CueList::removeCue: 範囲外のインデックスが指定されました。")
            + " index=" + juce::String(index) + ", numCues=" + juce::String(cues.size()));
        return;
    }

    cues.remove(index);

    if (selectedIndex >= cues.size())
        selectedIndex = cues.size() - 1;
}

void CueList::moveCue(int fromIndex, int toIndex)
{
    cues.move(fromIndex, toIndex);
}

int CueList::getSelectedIndex() const
{
    return selectedIndex;
}

void CueList::setSelectedIndex(int index)
{
    if (juce::isPositiveAndBelow(index, cues.size()) || (cues.isEmpty() && index == -1))
        selectedIndex = index;
}

void CueList::clear()
{
    cues.clear();
    selectedIndex = -1;
    randomPlaybackEnabled = false;
    interruptSourceKind = InterruptSourceKind::none;
    interruptCueId.clear();
    interruptFile = juce::File();
    sendChangeMessage();
}

bool CueList::isRandomPlaybackEnabled() const
{
    return randomPlaybackEnabled;
}

void CueList::setRandomPlaybackEnabled(bool shouldEnable)
{
    if (randomPlaybackEnabled == shouldEnable)
        return;

    randomPlaybackEnabled = shouldEnable;
    sendChangeMessage();
}

CueList::InterruptSourceKind CueList::getInterruptSourceKind() const
{
    return interruptSourceKind;
}

const juce::String& CueList::getInterruptCueId() const
{
    return interruptCueId;
}

const juce::File& CueList::getInterruptFile() const
{
    return interruptFile;
}

void CueList::setInterruptCue(const juce::String& cueId)
{
    if (cueId.isEmpty())
    {
        juce::Logger::writeToLog(utf8Text("CueList::setInterruptCue: cueIdが空です。"));
        return;
    }

    interruptSourceKind = InterruptSourceKind::cue;
    interruptCueId = cueId;
    interruptFile = juce::File();
    sendChangeMessage();
}

void CueList::setInterruptFile(const juce::File& file)
{
    if (file == juce::File())
    {
        juce::Logger::writeToLog(utf8Text("CueList::setInterruptFile: fileが空です。"));
        return;
    }

    interruptSourceKind = InterruptSourceKind::file;
    interruptCueId.clear();
    interruptFile = file;
    sendChangeMessage();
}

void CueList::clearInterruptSource()
{
    auto wasAlreadyCleared = interruptSourceKind == InterruptSourceKind::none
        && interruptCueId.isEmpty()
        && interruptFile == juce::File();

    interruptSourceKind = InterruptSourceKind::none;
    interruptCueId.clear();
    interruptFile = juce::File();

    if (!wasAlreadyCleared)
        sendChangeMessage();
}

juce::String CueList::interruptSourceKindToString(InterruptSourceKind kind)
{
    switch (kind)
    {
        case InterruptSourceKind::cue:  return "cue";
        case InterruptSourceKind::file: return "file";
        case InterruptSourceKind::none: break;
    }

    return "none";
}

CueList::InterruptSourceKind CueList::interruptSourceKindFromString(const juce::String& text)
{
    if (text == "cue")
        return InterruptSourceKind::cue;

    if (text == "file")
        return InterruptSourceKind::file;

    return InterruptSourceKind::none;
}

juce::var CueList::toVar() const
{
    juce::Array<juce::var> cueArray;
    for (auto& cue : cues)
        cueArray.add(cue.toVar());

    auto* obj = new juce::DynamicObject();
    obj->setProperty("formatVersion", 1);
    obj->setProperty("cues", cueArray);
    obj->setProperty("randomPlaybackEnabled", randomPlaybackEnabled);
    obj->setProperty("interruptSourceKind", interruptSourceKindToString(interruptSourceKind));
    obj->setProperty("interruptCueId", interruptCueId);
    obj->setProperty("interruptFilePath", interruptFile.getFullPathName());

    return juce::var(obj);
}

void CueList::restoreFromVar(const juce::var& sourceVar)
{
    cues.clear();
    selectedIndex = -1;

    if (auto* cueArray = sourceVar.getProperty("cues", juce::var()).getArray())
    {
        for (auto& cueVar : *cueArray)
            cues.add(Cue::fromVar(cueVar));
    }

    if (cues.size() > 0)
        selectedIndex = 0;

    randomPlaybackEnabled = static_cast<bool>(sourceVar.getProperty("randomPlaybackEnabled", false));

    interruptSourceKind = interruptSourceKindFromString(
        sourceVar.getProperty("interruptSourceKind", "none").toString());
    interruptCueId = sourceVar.getProperty("interruptCueId", juce::String()).toString();
    interruptFile = juce::File(sourceVar.getProperty("interruptFilePath", juce::String()).toString());

    if (interruptSourceKind == InterruptSourceKind::cue && interruptCueId.isEmpty())
        interruptSourceKind = InterruptSourceKind::none;

    if (interruptSourceKind == InterruptSourceKind::file && interruptFile == juce::File())
        interruptSourceKind = InterruptSourceKind::none;

    sendChangeMessage();
}
