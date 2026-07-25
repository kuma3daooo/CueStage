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
    for (auto& cue : cues)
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
}

juce::var CueList::toVar() const
{
    juce::Array<juce::var> cueArray;
    for (auto& cue : cues)
        cueArray.add(cue.toVar());

    auto* obj = new juce::DynamicObject();
    obj->setProperty("formatVersion", 1);
    obj->setProperty("cues", cueArray);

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

    sendChangeMessage();
}
