#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
class SimpleCompressorAudioProcessorEditor : public juce::AudioProcessorEditor, public juce::Timer
{
public:
    SimpleCompressorAudioProcessorEditor (SimpleCompressorAudioProcessor&, juce::AudioProcessorValueTreeState&);
    ~SimpleCompressorAudioProcessorEditor() override;

	// GUI setup
	static const unsigned int CANVAS_WIDTH = 1 + 3 + 1 + 3 + 1 + 2 + 1;
	static const unsigned int CANVAS_HEIGHT = 2 + 4 + 4 + 1;
	
	//==============================================================================
	void paint (juce::Graphics&) override;
    void resized() override;
	void timerCallback() override;
	
protected:
    SimpleCompressorAudioProcessor& audioProcessor;
	juce::AudioProcessorValueTreeState& valueTreeState;

	zazzGUI::PluginName m_pluginLabel;
	zazzGUI::RotarySlider m_thresholdSlider;
	zazzGUI::RotarySlider m_attackSlider;
	zazzGUI::RotarySlider m_releaseSlider;
	zazzGUI::RotarySlider m_volumeSlider;

	zazzGUI::GainReductionMeterComponent m_gainReductionMeter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleCompressorAudioProcessorEditor)
};
