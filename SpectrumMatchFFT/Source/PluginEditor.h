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
#include "../../../zazzVSTPlugins/Shared/GUI/ModernTextButton.h"
#include "../../../zazzVSTPlugins/Shared/GUI/ModernRotarySlider.h"
#include "../../../zazzVSTPlugins/Shared/GUI/PluginNameComponent.h"
#include "../../../zazzVSTPlugins/Shared/GUI/GroupLabelComponent.h"
#include "../../../zazzVSTPlugins/Shared/GUI/SingleSpectrumCurveComponent.h"
#include "../../../zazzVSTPlugins/Shared/GUI/QuadSpectrumCurveComponent.h"

//==============================================================================
class SpectrumMatchFFTAudioProcessorEditor : public juce::AudioProcessorEditor, juce::Timer
{
public:
    SpectrumMatchFFTAudioProcessorEditor (SpectrumMatchFFTAudioProcessor&, juce::AudioProcessorValueTreeState&);
    ~SpectrumMatchFFTAudioProcessorEditor() override;

	static const int CANVAS_WIDTH = 1 + 30 + 1;
	static const int CANVAS_HEIGHT = 2 + 1 + 5 + 1 + 1 + 5 + 1 + 4 + 1;
	
	//==============================================================================
	void timerCallback() override;
	void paint (juce::Graphics&) override;
    void resized() override;

	typedef juce::AudioProcessorValueTreeState::SliderAttachment SliderAttachment;
	typedef juce::AudioProcessorValueTreeState::ComboBoxAttachment ComboBoxAttachment;
	
protected:
    SpectrumMatchFFTAudioProcessor& audioProcessor;

	juce::AudioProcessorValueTreeState& valueTreeState;

	PluginNameComponent m_pluginLabel;

	GroupLabelComponent m_spectrumGroupLabel;
	GroupLabelComponent m_spectrumDiffGroupLabel;

	QuadSpectrumCurveComponent m_sourceTargetSpectrumCurveComponent;
	SingleSpectrumCurveComponent m_filterSpectrumComponent;

	ModernRotarySlider m_lowPassFilterSlider;
	ModernRotarySlider m_highPassFilterSlider;
	ModernRotarySlider m_frequencyShiftSlider;
	ModernRotarySlider m_resolutionSlider;
	ModernRotarySlider m_blendSlider;
	ModernRotarySlider m_ammountSlider;
	ModernRotarySlider m_volumeSlider;

	ModernTextButton m_learnSourceSpectrumAButton;
	ModernTextButton m_learnSourceSpectrumBButton;
	ModernTextButton m_learnSourceSpectrumCButton;
	ModernTextButton m_learnTargetSpectrumButton;

	ModernTextButton m_showSourceSpectrumAButton;
	ModernTextButton m_showSourceSpectrumBButton;
	ModernTextButton m_showSourceSpectrumCButton;
	ModernTextButton m_showTargetSpectrumButton;

	ModernTextButton m_loadSourceSpectrumAButton;
	ModernTextButton m_loadSourceSpectrumBButton;
	ModernTextButton m_loadSourceSpectrumCButton;
	ModernTextButton m_loadTargetSpectrumButton;

	ModernTextButton m_saveSourceSpectrumAButton;
	ModernTextButton m_saveSourceSpectrumBButton;
	ModernTextButton m_saveSourceSpectrumCButton;
	ModernTextButton m_saveTargetSpectrumButton;

	std::unique_ptr<juce::FileChooser> m_spectrumFileChooser;
	std::vector<float> m_sourceSpectrumAView;
	std::vector<float> m_sourceSpectrumBView;
	std::vector<float> m_sourceSpectrumCView;
	std::vector<float> m_targetSpectrumView;
	std::vector<float> m_filterSpectrumView;

	ModernTextButton m_clearSourceSpectrumAButton;
	ModernTextButton m_clearSourceSpectrumBButton;
	ModernTextButton m_clearSourceSpectrumCButton;
	ModernTextButton m_clearTargetSpectrumButton;

	juce::Label m_sourceALabel;
	juce::Label m_sourceBLabel;
	juce::Label m_sourceCLabel;
	juce::Label m_targetLabel;

	juce::Colour darkColor = juce::Colour::fromRGB(40, 42, 46);
	juce::Colour lightColor = juce::Colour::fromRGB(68, 68, 68);
	juce::Colour highlightColor = juce::Colour::fromRGB(255, 255, 190);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectrumMatchFFTAudioProcessorEditor)
};
