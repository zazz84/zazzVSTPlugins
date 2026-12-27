/*
 * Copyright (C) 2026 Filip Cenzak (filip.c@centrum.cz)
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
class LatencyAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    LatencyAudioProcessorEditor (LatencyAudioProcessor&, juce::AudioProcessorValueTreeState&);
    ~LatencyAudioProcessorEditor() override;

	static const unsigned int CANVAS_WIDTH = 2 + 3 + 2;
	static const unsigned int CANVAS_HEIGHT = 2 + 4 + 1;
	
	//==============================================================================
	void paint (juce::Graphics&) override;
    void resized() override;

	typedef juce::AudioProcessorValueTreeState::SliderAttachment SliderAttachment;
	typedef juce::AudioProcessorValueTreeState::ComboBoxAttachment ComboBoxAttachment;
	
protected:
    LatencyAudioProcessor& audioProcessor;

	juce::AudioProcessorValueTreeState& valueTreeState;

	zazzGUI::PluginName m_pluginLabel;
	zazzGUI::RotarySlider m_latencySlider;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LatencyAudioProcessorEditor)
};
