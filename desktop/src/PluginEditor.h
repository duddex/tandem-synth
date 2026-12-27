#pragma once

#include "PluginProcessor.h"

class TandemPanel;

class TandemEditor final : public juce::AudioProcessorEditor
{
public:
    explicit TandemEditor (TandemProcessor&);
    ~TandemEditor() override;

    void resized() override;

private:
    std::unique_ptr<TandemPanel> panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TandemEditor)
};
