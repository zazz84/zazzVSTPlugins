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
class SpectrumMatchFFTInstanceEditor : public juce::Component, private juce::Timer
{
public:
	SpectrumMatchFFTInstanceEditor(SpectrumMatchFFTAudioProcessor&, juce::AudioProcessorValueTreeState&, size_t instanceIndex);
	~SpectrumMatchFFTInstanceEditor() override;

	static constexpr int CANVAS_WIDTH = 1 + 30 + 1;
	static constexpr int CANVAS_HEIGHT = zazzGUI::GROUP_LABEL_HEIGHT + 
										 zazzGUI::SPECTRUM_HEIGHT + 
										 1 +
										 zazzGUI::GROUP_LABEL_HEIGHT +
										 zazzGUI::SPECTRUM_HEIGHT + 
										 1 +
										 zazzGUI::ROTARY_SLIDER_HEIGHT +
										 1;

	void paint(juce::Graphics&) override;
	void resized() override;

private:
	void timerCallback() override;

	SpectrumMatchFFTAudioProcessor& audioProcessor;
	zazzDSP::SpectrumMatchFFT& spectrumProcessor;
	juce::AudioProcessorValueTreeState& valueTreeState;
	const size_t m_instanceIndex;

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

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpectrumMatchFFTInstanceEditor)
};

class SpectrumMatchFFTAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
	SpectrumMatchFFTAudioProcessorEditor(SpectrumMatchFFTAudioProcessor&, juce::AudioProcessorValueTreeState&);
	~SpectrumMatchFFTAudioProcessorEditor() override;
	void paint(juce::Graphics&) override;
	void resized() override;

private:
	void timerCallback() override;

	SpectrumMatchFFTAudioProcessor& m_audioProcessor;
	std::vector<std::unique_ptr<SpectrumMatchFFTInstanceEditor>> m_instanceEditors;
	std::vector<float> m_finalSpectrumView;
	PluginNameComponent m_pluginLabel;
	GroupLabelComponent m_finalSpectrumGroupLabel;
	SingleSpectrumCurveComponent m_finalSpectrumComponent;
	juce::TabbedComponent m_tabs{ juce::TabbedButtonBar::TabsAtTop };
	juce::Colour darkColor = juce::Colour::fromRGB(40, 42, 46);

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpectrumMatchFFTAudioProcessorEditor)
};
