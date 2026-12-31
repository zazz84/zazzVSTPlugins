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
#include "../../../zazzVSTPlugins/Shared/GUI/SingleSpectrumCurveComponent.h"
#include "../../../zazzVSTPlugins/Shared/GUI/QuadSpectrumCurveComponent.h"
#include "../../../zazzVSTPlugins/Shared/GUI/ManualSpectrumCurveComponent.h"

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
	static const juce::Colour INACTIVE_COLOUR;
	static const juce::Colour ACTIVE_COLOUR;

	void timerCallback() override;

	SpectrumMatchFFTAudioProcessor& audioProcessor;
	zazzDSP::SpectrumMatchFFT& spectrumProcessor;
	juce::AudioProcessorValueTreeState& valueTreeState;
	const size_t m_instanceIndex;
	int m_displayFFTSize = 0;

	zazzGUI::GroupLabel m_spectrumGroupLabel;
	zazzGUI::GroupLabel m_spectrumDiffGroupLabel;
	QuadSpectrumCurveComponent m_sourceTargetSpectrumCurveComponent;
	SingleSpectrumCurveComponent m_filterSpectrumComponent;
	zazzGUI::RotarySlider m_lowPassFilterSlider;
	zazzGUI::RotarySlider m_highPassFilterSlider;
	zazzGUI::RotarySlider m_frequencyShiftSlider;
	zazzGUI::RotarySlider m_resolutionSlider;
	zazzGUI::RotarySlider m_blendSlider;
	zazzGUI::RotarySlider m_ammountSlider;
	zazzGUI::RotarySlider m_volumeSlider;
	zazzGUI::TextButton m_learnSourceSpectrumAButton;
	zazzGUI::TextButton m_learnSourceSpectrumBButton;
	zazzGUI::TextButton m_learnSourceSpectrumCButton;
	zazzGUI::TextButton m_learnTargetSpectrumButton;
	zazzGUI::TextButton m_showSourceSpectrumAButton;
	zazzGUI::TextButton m_showSourceSpectrumBButton;
	zazzGUI::TextButton m_showSourceSpectrumCButton;
	zazzGUI::TextButton m_showTargetSpectrumButton;
	zazzGUI::TextButton m_loadSourceSpectrumAButton;
	zazzGUI::TextButton m_loadSourceSpectrumBButton;
	zazzGUI::TextButton m_loadSourceSpectrumCButton;
	zazzGUI::TextButton m_loadTargetSpectrumButton;
	zazzGUI::TextButton m_saveSourceSpectrumAButton;
	zazzGUI::TextButton m_saveSourceSpectrumBButton;
	zazzGUI::TextButton m_saveSourceSpectrumCButton;
	zazzGUI::TextButton m_saveTargetSpectrumButton;
	std::unique_ptr<juce::FileChooser> m_spectrumFileChooser;
	std::vector<float> m_sourceSpectrumAView;
	std::vector<float> m_sourceSpectrumBView;
	std::vector<float> m_sourceSpectrumCView;
	std::vector<float> m_targetSpectrumView;
	std::vector<float> m_filterSpectrumView;
	zazzGUI::TextButton m_clearSourceSpectrumAButton;
	zazzGUI::TextButton m_clearSourceSpectrumBButton;
	zazzGUI::TextButton m_clearSourceSpectrumCButton;
	zazzGUI::TextButton m_clearTargetSpectrumButton;
	juce::Label m_sourceALabel;
	juce::Label m_sourceBLabel;
	juce::Label m_sourceCLabel;
	juce::Label m_targetLabel;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpectrumMatchFFTInstanceEditor)
};

class SpectrumMatchFFTAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
	SpectrumMatchFFTAudioProcessorEditor(SpectrumMatchFFTAudioProcessor&, juce::AudioProcessorValueTreeState&);
	~SpectrumMatchFFTAudioProcessorEditor() override;
	void paint(juce::Graphics&) override;
	void resized() override;

	static const int SHARED_PARAMS_HEIGHT = 3;

private:
	void timerCallback() override;

	SpectrumMatchFFTAudioProcessor& m_audioProcessor;
	std::vector<std::unique_ptr<SpectrumMatchFFTInstanceEditor>> m_instanceEditors;
	std::vector<float> m_finalSpectrumView;
	unsigned int m_manualSpectrumRevision = 0;
	unsigned int m_sharedEQCurveRevision = 0;
	zazzGUI::PluginName m_pluginLabel;
	zazzGUI::GroupLabel m_finalSpectrumGroupLabel;
	SingleSpectrumCurveComponent m_finalSpectrumComponent;
	ManualSpectrumCurveComponent m_manualSpectrumComponent;
	ManualSpectrumCurveComponent m_sharedEQCurveComponent;
	juce::Label m_fftSizeLabel;
	juce::ComboBox m_fftSizeComboBox;
	std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> m_fftSizeAttachment;
	int m_displayFFTSize = 0;
	juce::TabbedComponent m_tabs{ juce::TabbedButtonBar::TabsAtTop };

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpectrumMatchFFTAudioProcessorEditor)
};
