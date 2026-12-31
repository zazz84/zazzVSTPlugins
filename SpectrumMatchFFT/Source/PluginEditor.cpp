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

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "../../zazzDSP/Utilities/FileIO.h"

const juce::Colour SpectrumMatchFFTInstanceEditor::INACTIVE_COLOUR = juce::Colours::grey;
const juce::Colour SpectrumMatchFFTInstanceEditor::ACTIVE_COLOUR = zazzGUI::Colors::highlightColor;

//==============================================
SpectrumMatchFFTInstanceEditor::SpectrumMatchFFTInstanceEditor(SpectrumMatchFFTAudioProcessor& p, juce::AudioProcessorValueTreeState& vts, size_t instanceIndex)
	: audioProcessor(p),
	spectrumProcessor(p.getSpectrumMatchFFT(instanceIndex)),
	valueTreeState(vts),
	m_instanceIndex(instanceIndex),
	m_lowPassFilterSlider(vts, SpectrumMatchFFTAudioProcessor::getParameterID(SpectrumMatchFFTAudioProcessor::Parameters::LowPassFilter, instanceIndex).toStdString(), SpectrumMatchFFTAudioProcessor::paramsUnitNames[SpectrumMatchFFTAudioProcessor::Parameters::LowPassFilter], SpectrumMatchFFTAudioProcessor::labelNames[SpectrumMatchFFTAudioProcessor::Parameters::LowPassFilter]),
	m_highPassFilterSlider(vts, SpectrumMatchFFTAudioProcessor::getParameterID(SpectrumMatchFFTAudioProcessor::Parameters::HighPassFilter, instanceIndex).toStdString(), SpectrumMatchFFTAudioProcessor::paramsUnitNames[SpectrumMatchFFTAudioProcessor::Parameters::HighPassFilter], SpectrumMatchFFTAudioProcessor::labelNames[SpectrumMatchFFTAudioProcessor::Parameters::HighPassFilter]),
	m_frequencyShiftSlider(vts, SpectrumMatchFFTAudioProcessor::getParameterID(SpectrumMatchFFTAudioProcessor::Parameters::FrequencyShift, instanceIndex).toStdString(), SpectrumMatchFFTAudioProcessor::paramsUnitNames[SpectrumMatchFFTAudioProcessor::Parameters::FrequencyShift], SpectrumMatchFFTAudioProcessor::labelNames[SpectrumMatchFFTAudioProcessor::Parameters::FrequencyShift]),
	m_resolutionSlider(vts, SpectrumMatchFFTAudioProcessor::getParameterID(SpectrumMatchFFTAudioProcessor::Parameters::Resolution, instanceIndex).toStdString(), SpectrumMatchFFTAudioProcessor::paramsUnitNames[SpectrumMatchFFTAudioProcessor::Parameters::Resolution], SpectrumMatchFFTAudioProcessor::labelNames[SpectrumMatchFFTAudioProcessor::Parameters::Resolution]),
	m_blendSlider(vts, SpectrumMatchFFTAudioProcessor::getParameterID(SpectrumMatchFFTAudioProcessor::Parameters::Blend, instanceIndex).toStdString(), SpectrumMatchFFTAudioProcessor::paramsUnitNames[SpectrumMatchFFTAudioProcessor::Parameters::Blend], SpectrumMatchFFTAudioProcessor::labelNames[SpectrumMatchFFTAudioProcessor::Parameters::Blend]),
	m_ammountSlider(vts, SpectrumMatchFFTAudioProcessor::getParameterID(SpectrumMatchFFTAudioProcessor::Parameters::Ammount, instanceIndex).toStdString(), SpectrumMatchFFTAudioProcessor::paramsUnitNames[SpectrumMatchFFTAudioProcessor::Parameters::Ammount], SpectrumMatchFFTAudioProcessor::labelNames[SpectrumMatchFFTAudioProcessor::Parameters::Ammount]),
	m_volumeSlider(vts, SpectrumMatchFFTAudioProcessor::getParameterID(SpectrumMatchFFTAudioProcessor::Parameters::Volume, instanceIndex).toStdString(), SpectrumMatchFFTAudioProcessor::paramsUnitNames[SpectrumMatchFFTAudioProcessor::Parameters::Volume], SpectrumMatchFFTAudioProcessor::labelNames[SpectrumMatchFFTAudioProcessor::Parameters::Volume]),
	m_learnSourceSpectrumAButton(vts, "Learn", SpectrumMatchFFTAudioProcessor::getLearnParameterID(SpectrumMatchFFTAudioProcessor::SpectrumSlot::SourceA, instanceIndex).toStdString()),
	m_learnSourceSpectrumBButton(vts, "Learn", SpectrumMatchFFTAudioProcessor::getLearnParameterID(SpectrumMatchFFTAudioProcessor::SpectrumSlot::SourceB, instanceIndex).toStdString()),
	m_learnSourceSpectrumCButton(vts, "Learn", SpectrumMatchFFTAudioProcessor::getLearnParameterID(SpectrumMatchFFTAudioProcessor::SpectrumSlot::SourceC, instanceIndex).toStdString()),
	m_learnTargetSpectrumButton(vts, "Learn", SpectrumMatchFFTAudioProcessor::getLearnParameterID(SpectrumMatchFFTAudioProcessor::SpectrumSlot::Target, instanceIndex).toStdString()),
	m_spectrumGroupLabel("Source A + Source B + Source C + Target"),
	m_spectrumDiffGroupLabel("Filter Curve"),
	m_showSourceSpectrumAButton(vts, "A", SpectrumMatchFFTAudioProcessor::getShowParameterID(SpectrumMatchFFTAudioProcessor::SpectrumSlot::SourceA, instanceIndex).toStdString()),
	m_showSourceSpectrumBButton(vts, "B", SpectrumMatchFFTAudioProcessor::getShowParameterID(SpectrumMatchFFTAudioProcessor::SpectrumSlot::SourceB, instanceIndex).toStdString()),
	m_showSourceSpectrumCButton(vts, "C", SpectrumMatchFFTAudioProcessor::getShowParameterID(SpectrumMatchFFTAudioProcessor::SpectrumSlot::SourceC, instanceIndex).toStdString()),
	m_showTargetSpectrumButton(vts, "T", SpectrumMatchFFTAudioProcessor::getShowParameterID(SpectrumMatchFFTAudioProcessor::SpectrumSlot::Target, instanceIndex).toStdString()),
	m_loadSourceSpectrumAButton(vts, "Load", SpectrumMatchFFTAudioProcessor::getActionParameterID("Load Source A", instanceIndex).toStdString()),
	m_loadSourceSpectrumBButton(vts, "Load", SpectrumMatchFFTAudioProcessor::getActionParameterID("Load Source B", instanceIndex).toStdString()),
	m_loadSourceSpectrumCButton(vts, "Load", SpectrumMatchFFTAudioProcessor::getActionParameterID("Load Source C", instanceIndex).toStdString()),
	m_loadTargetSpectrumButton(vts, "Load", SpectrumMatchFFTAudioProcessor::getActionParameterID("Load Target", instanceIndex).toStdString()),
	m_saveSourceSpectrumAButton(vts, "Save", SpectrumMatchFFTAudioProcessor::getActionParameterID("Save Source A", instanceIndex).toStdString()),
	m_saveSourceSpectrumBButton(vts, "Save", SpectrumMatchFFTAudioProcessor::getActionParameterID("Save Source B", instanceIndex).toStdString()),
	m_saveSourceSpectrumCButton(vts, "Save", SpectrumMatchFFTAudioProcessor::getActionParameterID("Save Source C", instanceIndex).toStdString()),
	m_saveTargetSpectrumButton(vts, "Save", SpectrumMatchFFTAudioProcessor::getActionParameterID("Save Target", instanceIndex).toStdString()),
	m_clearSourceSpectrumAButton(vts, "X", SpectrumMatchFFTAudioProcessor::getActionParameterID("Clear Source A", instanceIndex).toStdString()),
	m_clearSourceSpectrumBButton(vts, "X", SpectrumMatchFFTAudioProcessor::getActionParameterID("Clear Source B", instanceIndex).toStdString()),
	m_clearSourceSpectrumCButton(vts, "X", SpectrumMatchFFTAudioProcessor::getActionParameterID("Clear Source C", instanceIndex).toStdString()),
	m_clearTargetSpectrumButton(vts, "X", SpectrumMatchFFTAudioProcessor::getActionParameterID("Clear Target", instanceIndex).toStdString()),
	m_sourceALabel("Source A", "Source A"),
	m_sourceBLabel("Source B", "Source B"),
	m_sourceCLabel("Source C", "Source C"),
	m_targetLabel("Target", "Target")
{
	addAndMakeVisible(m_spectrumGroupLabel);
	addAndMakeVisible(m_spectrumDiffGroupLabel);


	addAndMakeVisible(m_sourceTargetSpectrumCurveComponent);
	addAndMakeVisible(m_filterSpectrumComponent);

	addAndMakeVisible(m_lowPassFilterSlider);
	addAndMakeVisible(m_highPassFilterSlider);
	addAndMakeVisible(m_frequencyShiftSlider);
	addAndMakeVisible(m_resolutionSlider);
	addAndMakeVisible(m_blendSlider);
	addAndMakeVisible(m_ammountSlider);
	addAndMakeVisible(m_volumeSlider);

	addAndMakeVisible(m_sourceALabel);
	addAndMakeVisible(m_sourceBLabel);
	addAndMakeVisible(m_sourceCLabel);
	addAndMakeVisible(m_targetLabel);
	
	const float fontSize = 10.0f;
	m_sourceALabel.setFont(juce::Font(fontSize));
	m_sourceBLabel.setFont(juce::Font(fontSize));
	m_sourceCLabel.setFont(juce::Font(fontSize));
	m_targetLabel.setFont(juce::Font(fontSize));

	m_sourceALabel.setColour(juce::Label::textColourId, INACTIVE_COLOUR);
	m_sourceBLabel.setColour(juce::Label::textColourId, INACTIVE_COLOUR);
	m_sourceCLabel.setColour(juce::Label::textColourId, INACTIVE_COLOUR);
	m_targetLabel.setColour(juce::Label::textColourId, INACTIVE_COLOUR);

	addAndMakeVisible(m_learnSourceSpectrumAButton);
	addAndMakeVisible(m_learnSourceSpectrumBButton);
	addAndMakeVisible(m_learnSourceSpectrumCButton);
	addAndMakeVisible(m_learnTargetSpectrumButton);

	addAndMakeVisible(m_showSourceSpectrumAButton);
	addAndMakeVisible(m_showSourceSpectrumBButton);
	addAndMakeVisible(m_showSourceSpectrumCButton);
	addAndMakeVisible(m_showTargetSpectrumButton);

	addAndMakeVisible(m_loadSourceSpectrumAButton);
	addAndMakeVisible(m_loadSourceSpectrumBButton);
	addAndMakeVisible(m_loadSourceSpectrumCButton);
	addAndMakeVisible(m_loadTargetSpectrumButton);

	addAndMakeVisible(m_saveSourceSpectrumAButton);
	addAndMakeVisible(m_saveSourceSpectrumBButton);
	addAndMakeVisible(m_saveSourceSpectrumCButton);
	addAndMakeVisible(m_saveTargetSpectrumButton);

	addAndMakeVisible(m_clearSourceSpectrumAButton);
	addAndMakeVisible(m_clearSourceSpectrumBButton);
	addAndMakeVisible(m_clearSourceSpectrumCButton);
	addAndMakeVisible(m_clearTargetSpectrumButton);

	m_showSourceSpectrumAButton.setBorder(20);
	m_showSourceSpectrumBButton.setBorder(20);
	m_showSourceSpectrumCButton.setBorder(20);
	m_showTargetSpectrumButton.setBorder(20);

	m_learnSourceSpectrumAButton.setBorder(10);
	m_learnSourceSpectrumBButton.setBorder(10);
	m_learnSourceSpectrumCButton.setBorder(10);
	m_learnTargetSpectrumButton.setBorder(10);

	m_loadSourceSpectrumAButton.setBorder(10);
	m_loadSourceSpectrumBButton.setBorder(10);
	m_loadSourceSpectrumCButton.setBorder(10);
	m_loadTargetSpectrumButton.setBorder(10);

	m_loadSourceSpectrumAButton.setClickingTogglesState(false);
	m_loadSourceSpectrumBButton.setClickingTogglesState(false);
	m_loadSourceSpectrumCButton.setClickingTogglesState(false);
	m_loadTargetSpectrumButton.setClickingTogglesState(false);

	m_saveSourceSpectrumAButton.setBorder(10);
	m_saveSourceSpectrumBButton.setBorder(10);
	m_saveSourceSpectrumCButton.setBorder(10);
	m_saveTargetSpectrumButton.setBorder(10);

	m_saveSourceSpectrumAButton.setClickingTogglesState(false);
	m_saveSourceSpectrumBButton.setClickingTogglesState(false);
	m_saveSourceSpectrumCButton.setClickingTogglesState(false);
	m_saveTargetSpectrumButton.setClickingTogglesState(false);

	m_loadSourceSpectrumAButton.getTextButton().onClick = [this]
	{
		zazzDSP::FileIO::loadFloatArrayFromJson(m_spectrumFileChooser, [this](std::vector<float> spectrum)
		{
			if (!spectrumProcessor.loadSpectrumFromFile(SpectrumMatchFFTAudioProcessor::SpectrumSlot::SourceA, spectrum))
			{
				juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "Spectrum Load", "A spectrum load is already pending. Please try again shortly.");
			}
		}, audioProcessor.getNumBins());
	};
	m_loadSourceSpectrumBButton.getTextButton().onClick = [this]
	{
		zazzDSP::FileIO::loadFloatArrayFromJson(m_spectrumFileChooser, [this](std::vector<float> spectrum)
		{
			if (!spectrumProcessor.loadSpectrumFromFile(SpectrumMatchFFTAudioProcessor::SpectrumSlot::SourceB, spectrum))
			{
				juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "Spectrum Load", "A spectrum load is already pending. Please try again shortly.");
			}
		}, audioProcessor.getNumBins());
	};
	m_loadSourceSpectrumCButton.getTextButton().onClick = [this]
	{
		zazzDSP::FileIO::loadFloatArrayFromJson(m_spectrumFileChooser, [this](std::vector<float> spectrum)
		{
			if (!spectrumProcessor.loadSpectrumFromFile(SpectrumMatchFFTAudioProcessor::SpectrumSlot::SourceC, spectrum))
			{
				juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "Spectrum Load", "A spectrum load is already pending. Please try again shortly.");
			}
		}, audioProcessor.getNumBins());
	};
	m_loadTargetSpectrumButton.getTextButton().onClick = [this]
	{
		zazzDSP::FileIO::loadFloatArrayFromJson(m_spectrumFileChooser, [this](std::vector<float> spectrum)
		{
			if (!spectrumProcessor.loadSpectrumFromFile(SpectrumMatchFFTAudioProcessor::SpectrumSlot::Target, spectrum))
			{
				juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "Spectrum Load", "A spectrum load is already pending. Please try again shortly.");
			}
		}, audioProcessor.getNumBins());
	};

	m_saveSourceSpectrumAButton.getTextButton().onClick = [this]
	{
		std::vector<float> spectrum;
		spectrumProcessor.copySpectrumSnapshot(zazzDSP::SpectrumMatchFFT::SpectrumSnapshot::SourceA, spectrum);
		zazzDSP::FileIO::saveFloatArrayAsJson(spectrum, "SpectrumA", m_spectrumFileChooser);
	};
	m_saveSourceSpectrumBButton.getTextButton().onClick = [this]
	{
		std::vector<float> spectrum;
		spectrumProcessor.copySpectrumSnapshot(zazzDSP::SpectrumMatchFFT::SpectrumSnapshot::SourceB, spectrum);
		zazzDSP::FileIO::saveFloatArrayAsJson(spectrum, "SpectrumB", m_spectrumFileChooser);
	};
	m_saveSourceSpectrumCButton.getTextButton().onClick = [this]
	{
		std::vector<float> spectrum;
		spectrumProcessor.copySpectrumSnapshot(zazzDSP::SpectrumMatchFFT::SpectrumSnapshot::SourceC, spectrum);
		zazzDSP::FileIO::saveFloatArrayAsJson(spectrum, "SpectrumC", m_spectrumFileChooser);
	};
	m_saveTargetSpectrumButton.getTextButton().onClick = [this]
	{
		std::vector<float> spectrum;
		spectrumProcessor.copySpectrumSnapshot(zazzDSP::SpectrumMatchFFT::SpectrumSnapshot::Target, spectrum);
		zazzDSP::FileIO::saveFloatArrayAsJson(spectrum, "TargetSpectrum", m_spectrumFileChooser);
	};

	m_clearSourceSpectrumAButton.setBorder(10);
	m_clearSourceSpectrumBButton.setBorder(10);
	m_clearSourceSpectrumCButton.setBorder(10);
	m_clearTargetSpectrumButton.setBorder(10);

	m_clearSourceSpectrumAButton.setClickingTogglesState(false);
	m_clearSourceSpectrumBButton.setClickingTogglesState(false);
	m_clearSourceSpectrumCButton.setClickingTogglesState(false);
	m_clearTargetSpectrumButton.setClickingTogglesState(false);

	m_clearSourceSpectrumAButton.getTextButton().onClick = [this]
	{
		spectrumProcessor.clearSpectrum(SpectrumMatchFFTAudioProcessor::SpectrumSlot::SourceA);
		m_sourceTargetSpectrumCurveComponent.clearSpectrum(QuadSpectrumCurveComponent::SpectrumIndex::SourceSpectrum1);
	};
	m_clearSourceSpectrumBButton.getTextButton().onClick = [this]
	{
		spectrumProcessor.clearSpectrum(SpectrumMatchFFTAudioProcessor::SpectrumSlot::SourceB);
		m_sourceTargetSpectrumCurveComponent.clearSpectrum(QuadSpectrumCurveComponent::SpectrumIndex::SourceSpectrum2);
	};
	m_clearSourceSpectrumCButton.getTextButton().onClick = [this]
	{
		spectrumProcessor.clearSpectrum(SpectrumMatchFFTAudioProcessor::SpectrumSlot::SourceC);
		m_sourceTargetSpectrumCurveComponent.clearSpectrum(QuadSpectrumCurveComponent::SpectrumIndex::SourceSpectrum3);
	};
	m_clearTargetSpectrumButton.getTextButton().onClick = [this]
	{
		spectrumProcessor.clearSpectrum(SpectrumMatchFFTAudioProcessor::SpectrumSlot::Target);
		m_sourceTargetSpectrumCurveComponent.clearSpectrum(QuadSpectrumCurveComponent::SpectrumIndex::TargetSpectrum);
	};

	// TODO: Add logic to toggle buttons and ensure only one is active at a time
	m_learnSourceSpectrumAButton.getTextButton().onClick = [this]
	{
		//m_learnSourceSpectrumAButton.getTextButton().setToggleState(true, juce::NotificationType::dontSendNotification);
		m_learnSourceSpectrumBButton.getTextButton().setToggleState(false, juce::NotificationType::dontSendNotification);
		m_learnTargetSpectrumButton.getTextButton().setToggleState(false, juce::NotificationType::dontSendNotification);
		m_learnTargetSpectrumButton.getTextButton().setToggleState(false, juce::NotificationType::dontSendNotification);
	};

	m_learnSourceSpectrumBButton.getTextButton().onClick = [this]
	{
		m_learnSourceSpectrumAButton.getTextButton().setToggleState(false, juce::NotificationType::dontSendNotification);
		//m_learnSourceSpectrumBButton.getTextButton().setToggleState(true, juce::NotificationType::dontSendNotification);
		m_learnSourceSpectrumCButton.getTextButton().setToggleState(false, juce::NotificationType::dontSendNotification);
		m_learnTargetSpectrumButton.getTextButton().setToggleState(false, juce::NotificationType::dontSendNotification);
	};

	m_learnSourceSpectrumCButton.getTextButton().onClick = [this]
	{
		m_learnSourceSpectrumAButton.getTextButton().setToggleState(false, juce::NotificationType::dontSendNotification);
		m_learnSourceSpectrumBButton.getTextButton().setToggleState(false, juce::NotificationType::dontSendNotification);
		//m_learnSourceSpectrumCButton.getTextButton().setToggleState(true, juce::NotificationType::dontSendNotification);
		m_learnTargetSpectrumButton.getTextButton().setToggleState(false, juce::NotificationType::dontSendNotification);
	};

	m_learnTargetSpectrumButton.getTextButton().onClick = [this]
	{
		m_learnSourceSpectrumAButton.getTextButton().setToggleState(false, juce::NotificationType::dontSendNotification);
		m_learnSourceSpectrumBButton.getTextButton().setToggleState(false, juce::NotificationType::dontSendNotification);
		m_learnSourceSpectrumCButton.getTextButton().setToggleState(false, juce::NotificationType::dontSendNotification);
		//m_learnTargetSpectrumButton.getTextButton().setToggleState(true, juce::NotificationType::dontSendNotification);
	};

	m_showSourceSpectrumAButton.getTextButton().onClick = [this]
	{
		bool state = m_showSourceSpectrumAButton.getTextButton().getToggleState();
		m_sourceTargetSpectrumCurveComponent.setSpectrumEnabled(QuadSpectrumCurveComponent::SpectrumIndex::SourceSpectrum1, state);
	};
	m_showSourceSpectrumBButton.getTextButton().onClick = [this]
	{
		bool state = m_showSourceSpectrumBButton.getTextButton().getToggleState();
		m_sourceTargetSpectrumCurveComponent.setSpectrumEnabled(QuadSpectrumCurveComponent::SpectrumIndex::SourceSpectrum2, state);
	};
	m_showSourceSpectrumCButton.getTextButton().onClick = [this]
	{
		bool state = m_showSourceSpectrumCButton.getTextButton().getToggleState();
		m_sourceTargetSpectrumCurveComponent.setSpectrumEnabled(QuadSpectrumCurveComponent::SpectrumIndex::SourceSpectrum3, state);
	};
	m_showTargetSpectrumButton.getTextButton().onClick = [this]
	{
		bool state = m_showTargetSpectrumButton.getTextButton().getToggleState();
		m_sourceTargetSpectrumCurveComponent.setSpectrumEnabled(QuadSpectrumCurveComponent::SpectrumIndex::TargetSpectrum, state);
	};


	m_displayFFTSize = audioProcessor.getFFTSize();
	m_sourceTargetSpectrumCurveComponent.setFFTSize(m_displayFFTSize);
	m_sourceTargetSpectrumCurveComponent.setSampleRate(audioProcessor.getSampleRate());
	m_sourceTargetSpectrumCurveComponent.setMagnitudeRangeDb(-80.0f, -12.0f);

	m_filterSpectrumComponent.setFFTSize(audioProcessor.getFFTSize());
	m_filterSpectrumComponent.setSampleRate(audioProcessor.getSampleRate());
	m_filterSpectrumComponent.setMagnitudeRangeDb(-24.0f, 24.0f);

	startTimerHz(15.0f);
}

SpectrumMatchFFTInstanceEditor::~SpectrumMatchFFTInstanceEditor()
{
	stopTimer();
}

//==============================================================================
void SpectrumMatchFFTInstanceEditor::timerCallback()
{
	if (m_displayFFTSize != spectrumProcessor.getFFTSize())
	{
		m_displayFFTSize = spectrumProcessor.getFFTSize();
		m_sourceTargetSpectrumCurveComponent.setFFTSize(m_displayFFTSize);
		m_sourceTargetSpectrumCurveComponent.setSampleRate(audioProcessor.getSampleRate());
		m_filterSpectrumComponent.setFFTSize(m_displayFFTSize);
		m_filterSpectrumComponent.setSampleRate(audioProcessor.getSampleRate());
	}

	spectrumProcessor.copySpectrumSnapshot(zazzDSP::SpectrumMatchFFT::SpectrumSnapshot::RuntimeSourceA, m_sourceSpectrumAView);
	spectrumProcessor.copySpectrumSnapshot(zazzDSP::SpectrumMatchFFT::SpectrumSnapshot::RuntimeSourceB, m_sourceSpectrumBView);
	spectrumProcessor.copySpectrumSnapshot(zazzDSP::SpectrumMatchFFT::SpectrumSnapshot::RuntimeSourceC, m_sourceSpectrumCView);
	spectrumProcessor.copySpectrumSnapshot(zazzDSP::SpectrumMatchFFT::SpectrumSnapshot::RuntimeTarget, m_targetSpectrumView);
	spectrumProcessor.copySpectrumSnapshot(zazzDSP::SpectrumMatchFFT::SpectrumSnapshot::RuntimeFilter, m_filterSpectrumView);

	const auto& sourceSpectrum1 = m_sourceSpectrumAView;
	m_sourceALabel.setColour(juce::Label::textColourId, sourceSpectrum1.empty() ? INACTIVE_COLOUR : ACTIVE_COLOUR);
	if (!sourceSpectrum1.empty())
	{
		m_sourceTargetSpectrumCurveComponent.setSpectrum(sourceSpectrum1, QuadSpectrumCurveComponent::SpectrumIndex::SourceSpectrum1);
	}
	else
	{
		m_sourceTargetSpectrumCurveComponent.clearSpectrum(QuadSpectrumCurveComponent::SpectrumIndex::SourceSpectrum1);
	}

	const auto& sourceSpectrum2 = m_sourceSpectrumBView;
	m_sourceBLabel.setColour(juce::Label::textColourId, sourceSpectrum2.empty() ? INACTIVE_COLOUR : ACTIVE_COLOUR);
	if (!sourceSpectrum2.empty())
	{
		m_sourceTargetSpectrumCurveComponent.setSpectrum(sourceSpectrum2, QuadSpectrumCurveComponent::SpectrumIndex::SourceSpectrum2);
	}
	else
	{
		m_sourceTargetSpectrumCurveComponent.clearSpectrum(QuadSpectrumCurveComponent::SpectrumIndex::SourceSpectrum2);
	}

	const auto& sourceSpectrum3 = m_sourceSpectrumCView;
	m_sourceCLabel.setColour(juce::Label::textColourId, sourceSpectrum3.empty() ? INACTIVE_COLOUR : ACTIVE_COLOUR);
	if (!sourceSpectrum3.empty())
	{
		m_sourceTargetSpectrumCurveComponent.setSpectrum(sourceSpectrum3, QuadSpectrumCurveComponent::SpectrumIndex::SourceSpectrum3);
	}
	else
	{
		m_sourceTargetSpectrumCurveComponent.clearSpectrum(QuadSpectrumCurveComponent::SpectrumIndex::SourceSpectrum3);
	}

	const auto& targetSpectrum = m_targetSpectrumView;
	m_targetLabel.setColour(juce::Label::textColourId, targetSpectrum.empty() ? INACTIVE_COLOUR : ACTIVE_COLOUR);
	if (!targetSpectrum.empty())
	{
		m_sourceTargetSpectrumCurveComponent.setSpectrum(targetSpectrum, QuadSpectrumCurveComponent::SpectrumIndex::TargetSpectrum);
	}
	else
	{
		m_sourceTargetSpectrumCurveComponent.clearSpectrum(QuadSpectrumCurveComponent::SpectrumIndex::TargetSpectrum);
	}

	if (!sourceSpectrum1.empty() && !targetSpectrum.empty() && !m_filterSpectrumView.empty())
	{
		m_filterSpectrumComponent.setSpectrum(m_filterSpectrumView);
	}
	else
	{
		m_filterSpectrumComponent.clearSpectrum();
	}
}

void SpectrumMatchFFTInstanceEditor::paint(juce::Graphics& g)
{
	g.fillAll(zazzGUI::Colors::darkColor);
}

void SpectrumMatchFFTInstanceEditor::resized()
{
	const int width = getWidth();

	const int pixelSize = width / CANVAS_WIDTH;
	const int pixelSizeHalf = pixelSize / 2;
	const int pixelSize15 = pixelSize + pixelSizeHalf;
	const int pixelSize2 = pixelSize + pixelSize;
	const int pixelSize3 = pixelSize2 + pixelSize;
	const int pixelSize4 = pixelSize3 + pixelSize;
	const int pixelSize5 = pixelSize4 + pixelSize;

	// Set size
	m_spectrumGroupLabel.setSize(width, pixelSize);
	m_spectrumDiffGroupLabel.setSize(width, pixelSize);

	m_sourceTargetSpectrumCurveComponent.setSize(width - pixelSize2, pixelSize5);
	m_filterSpectrumComponent.setSize(width - pixelSize2, pixelSize5);

	m_lowPassFilterSlider.setSize(pixelSize3, pixelSize4);
	m_highPassFilterSlider.setSize(pixelSize3, pixelSize4);
	m_frequencyShiftSlider.setSize(pixelSize3, pixelSize4);
	m_resolutionSlider.setSize(pixelSize3, pixelSize4);
	m_blendSlider.setSize(pixelSize3, pixelSize4);
	m_ammountSlider.setSize(pixelSize3, pixelSize4);
	m_volumeSlider.setSize(pixelSize3, pixelSize4);

	m_sourceALabel.setSize(pixelSize15, pixelSize);
	m_sourceBLabel.setSize(pixelSize15, pixelSize);
	m_sourceCLabel.setSize(pixelSize15, pixelSize);
	m_targetLabel.setSize(pixelSize15, pixelSize);

	m_learnSourceSpectrumAButton.setSize(pixelSize15, pixelSize);
	m_learnSourceSpectrumBButton.setSize(pixelSize15, pixelSize);
	m_learnSourceSpectrumCButton.setSize(pixelSize15, pixelSize);
	m_learnTargetSpectrumButton.setSize(pixelSize15, pixelSize);

	m_showSourceSpectrumAButton.setSize(pixelSize, pixelSize);
	m_showSourceSpectrumBButton.setSize(pixelSize, pixelSize);
	m_showSourceSpectrumCButton.setSize(pixelSize, pixelSize);
	m_showTargetSpectrumButton.setSize(pixelSize, pixelSize);

	m_loadSourceSpectrumAButton.setSize(pixelSize15, pixelSize);
	m_loadSourceSpectrumBButton.setSize(pixelSize15, pixelSize);
	m_loadSourceSpectrumCButton.setSize(pixelSize15, pixelSize);
	m_loadTargetSpectrumButton.setSize(pixelSize15, pixelSize);

	m_saveSourceSpectrumAButton.setSize(pixelSize15, pixelSize);
	m_saveSourceSpectrumBButton.setSize(pixelSize15, pixelSize);
	m_saveSourceSpectrumCButton.setSize(pixelSize15, pixelSize);
	m_saveTargetSpectrumButton.setSize(pixelSize15, pixelSize);

	m_clearSourceSpectrumAButton.setSize(pixelSize, pixelSize);
	m_clearSourceSpectrumBButton.setSize(pixelSize, pixelSize);
	m_clearSourceSpectrumCButton.setSize(pixelSize, pixelSize);
	m_clearTargetSpectrumButton.setSize(pixelSize, pixelSize);

	//Set position
	//const int row1 = 0;
	const int row2 = 0;
	const int row3 = row2 + pixelSize;
	const int row4 = row3 + pixelSize5;
	const int row5 = row4 + pixelSize;
	const int row6 = row5 + pixelSize;
	const int row7 = row6 + pixelSize5;
	const int row8 = row7 + pixelSize;


	const int column1 = 0;
	const int column2 = column1 + pixelSize;
	const int column3 = column2 + pixelSize2;
	const int column4 = column3 + pixelSize15;
	const int column5 = column4 + pixelSize15;
	const int column6 = column5 + pixelSize15;
	const int column7 = column6 + pixelSize2 + pixelSizeHalf;
	const int column8 = column7 + pixelSize3;
	const int column9 = column8 + pixelSize3;
	const int column10 = column9 + pixelSize3;
	const int column11 = column10 + pixelSize3;
	const int column12 = column11 + pixelSize3;
	const int column13 = column12 + pixelSize3;

	m_spectrumGroupLabel.setTopLeftPosition(column1, row2);
	
	m_sourceTargetSpectrumCurveComponent.setTopLeftPosition(column2, row3);

	const int widthHalf = width / 2;
	m_showSourceSpectrumAButton.setTopLeftPosition(widthHalf - pixelSize2, row4);
	m_showSourceSpectrumBButton.setTopLeftPosition(widthHalf - pixelSize, row4);
	m_showSourceSpectrumCButton.setTopLeftPosition(widthHalf, row4);
	m_showTargetSpectrumButton.setTopLeftPosition(widthHalf + pixelSize, row4);

	m_spectrumDiffGroupLabel.setTopLeftPosition(column1, row5);

	m_filterSpectrumComponent.setTopLeftPosition(column2, row6);

	const int subRow1 = row8;
	const int subRow2 = subRow1 + pixelSize;
	const int subRow3 = subRow2 + pixelSize;
	const int subRow4 = subRow3 + pixelSize;

	m_sourceALabel.setTopLeftPosition(column2, subRow1);
	m_sourceBLabel.setTopLeftPosition(column2, subRow2);
	m_sourceCLabel.setTopLeftPosition(column2, subRow3);
	m_targetLabel.setTopLeftPosition(column2, subRow4);

	m_learnSourceSpectrumAButton.setTopLeftPosition	(column3, subRow1);
	m_learnSourceSpectrumBButton.setTopLeftPosition	(column3, subRow2);
	m_learnSourceSpectrumCButton.setTopLeftPosition	(column3, subRow3);
	m_learnTargetSpectrumButton.setTopLeftPosition	(column3, subRow4);

	m_loadSourceSpectrumAButton.setTopLeftPosition(column4, subRow1);
	m_loadSourceSpectrumBButton.setTopLeftPosition(column4, subRow2);
	m_loadSourceSpectrumCButton.setTopLeftPosition(column4, subRow3);
	m_loadTargetSpectrumButton.setTopLeftPosition(column4, subRow4);

	m_saveSourceSpectrumAButton.setTopLeftPosition(column5, subRow1);
	m_saveSourceSpectrumBButton.setTopLeftPosition(column5, subRow2);
	m_saveSourceSpectrumCButton.setTopLeftPosition(column5, subRow3);
	m_saveTargetSpectrumButton.setTopLeftPosition(column5, subRow4);

	m_clearSourceSpectrumAButton.setTopLeftPosition(column6, subRow1);
	m_clearSourceSpectrumBButton.setTopLeftPosition(column6, subRow2);
	m_clearSourceSpectrumCButton.setTopLeftPosition(column6, subRow3);
	m_clearTargetSpectrumButton.setTopLeftPosition(column6, subRow4);

	m_highPassFilterSlider.setTopLeftPosition	(column7, row8);
	m_lowPassFilterSlider.setTopLeftPosition	(column8, row8);
	m_frequencyShiftSlider.setTopLeftPosition	(column9, row8);
	m_resolutionSlider.setTopLeftPosition		(column10, row8);
	m_blendSlider.setTopLeftPosition			(column11, row8);
	m_ammountSlider.setTopLeftPosition			(column12, row8);
	m_volumeSlider.setTopLeftPosition			(column13, row8);
}

SpectrumMatchFFTAudioProcessorEditor::SpectrumMatchFFTAudioProcessorEditor(
	SpectrumMatchFFTAudioProcessor& processor, juce::AudioProcessorValueTreeState& valueTreeState)
	: juce::AudioProcessorEditor(&processor),
	  m_audioProcessor(processor),
	  m_pluginLabel("zazz::SpectrumMatchFFT"),
	  m_finalSpectrumGroupLabel("Final Filter Curve"),
	  m_fftSizeLabel("FFT Size", "FFT Size")
{
	addAndMakeVisible(m_pluginLabel);
	addAndMakeVisible(m_fftSizeLabel);
	m_fftSizeComboBox.addItemList({ "512", "1024", "2048", "4096", "8192", "16384" }, 1);
	addAndMakeVisible(m_fftSizeComboBox);
	m_fftSizeLabel.setJustificationType(juce::Justification::centredRight);
	m_fftSizeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
		valueTreeState, SpectrumMatchFFTAudioProcessor::getFFTSizeParameterID(), m_fftSizeComboBox);
	addAndMakeVisible(m_finalSpectrumGroupLabel);
	addAndMakeVisible(m_finalSpectrumComponent);
	addAndMakeVisible(m_tabs);
	m_displayFFTSize = processor.getFFTSize();
	m_finalSpectrumComponent.setFFTSize(m_displayFFTSize);
	m_finalSpectrumComponent.setSampleRate(processor.getSampleRate());
	m_finalSpectrumComponent.setMagnitudeRangeDb(-24.0f, 24.0f);
	m_manualSpectrumComponent.setFFTSize(processor.getFFTSize());
	m_manualSpectrumComponent.setSampleRate(processor.getSampleRate());
	m_manualSpectrumComponent.setMagnitudeRangeDb(-24.0f, 24.0f);
	m_sharedEQCurveComponent.setFFTSize(processor.getFFTSize());
	m_sharedEQCurveComponent.setSampleRate(processor.getSampleRate());
	m_sharedEQCurveComponent.setMagnitudeRangeDb(-24.0f, 24.0f);
	m_tabs.setTabBarDepth(30);
	m_instanceEditors.reserve(processor.getNumMatchInstances());
	for (size_t instanceIndex = 0; instanceIndex < processor.getNumMatchInstances(); ++instanceIndex)
	{
		auto instanceEditor = std::make_unique<SpectrumMatchFFTInstanceEditor>(processor, valueTreeState, instanceIndex);
		m_tabs.addTab("Spectrum Match " + juce::String(static_cast<int>(instanceIndex + 1)), zazzGUI::Colors::darkColor,
			instanceEditor.get(), false);
		m_instanceEditors.push_back(std::move(instanceEditor));
	}
	std::vector<SpectrumMatchFFTAudioProcessor::ManualSpectrumPoint> manualPoints;
	ManualSpectrumFilterSettings manualFilterSettings;
	if (processor.copyManualSpectrumPoints(manualPoints, manualFilterSettings))
	{
		m_manualSpectrumComponent.setFilterSettings({ manualFilterSettings.highPassFrequencyHz,
			manualFilterSettings.highPassSlopeDbPerOctave, manualFilterSettings.lowPassFrequencyHz,
			manualFilterSettings.lowPassSlopeDbPerOctave });
		std::vector<ManualSpectrumCurveComponent::ControlPoint> controlPoints;
		controlPoints.reserve(manualPoints.size());
		for (const auto& point : manualPoints)
			controlPoints.push_back({ point.frequencyHz, point.gainDb, point.controlsFftBins, point.widthBins });
		m_manualSpectrumComponent.setControlPoints(controlPoints);
	}
	std::vector<SharedEQCurvePoint> sharedEQPoints;
	ManualSpectrumFilterSettings sharedFilterSettings;
	processor.copySharedEQCurvePoints(sharedEQPoints, sharedFilterSettings);
	m_sharedEQCurveComponent.setFilterSettings({ sharedFilterSettings.highPassFrequencyHz,
		sharedFilterSettings.highPassSlopeDbPerOctave, sharedFilterSettings.lowPassFrequencyHz,
		sharedFilterSettings.lowPassSlopeDbPerOctave });
	if (!sharedEQPoints.empty())
	{
		std::vector<ManualSpectrumCurveComponent::ControlPoint> controlPoints;
		controlPoints.reserve(sharedEQPoints.size());
		for (const auto& point : sharedEQPoints)
			controlPoints.push_back({ point.frequencyHz, point.gainDb, point.controlsFftBins, point.widthBins });
		m_sharedEQCurveComponent.setControlPoints(controlPoints);
	}
	m_manualSpectrumRevision = processor.getManualSpectrumRevision();
	m_sharedEQCurveRevision = processor.getSharedEQCurveRevision();
	m_tabs.addTab("Custom EQ Curve", zazzGUI::Colors::darkColor, &m_manualSpectrumComponent, false);
	m_tabs.addTab("Shared EQ Curve", zazzGUI::Colors::darkColor, &m_sharedEQCurveComponent, false);
	startTimerHz(15);

	setResizable(true, true);
	const int pixelSize = 30;
	const int canvasWidth = SpectrumMatchFFTInstanceEditor::CANVAS_WIDTH * pixelSize;
	const int canvasHeight = (zazzGUI::PLUGIN_NAME_HEIGHT + zazzGUI::GROUP_LABEL_HEIGHT + zazzGUI::SPECTRUM_HEIGHT + zazzGUI::TAB_HEADER_HEIGHT + SpectrumMatchFFTInstanceEditor::CANVAS_HEIGHT + SHARED_PARAMS_HEIGHT) * pixelSize;
	setSize(canvasWidth, canvasHeight);
	if (auto* constrainer = getConstrainer())
	{
		constexpr int minScale = 50;
		constexpr int maxScale = 200;
		constrainer->setFixedAspectRatio(static_cast<double>(canvasWidth) / canvasHeight);
		constrainer->setSizeLimits(minScale * canvasWidth / 100, minScale * canvasHeight / 100,
			maxScale * canvasWidth / 100, maxScale * canvasHeight / 100);
	}
}

SpectrumMatchFFTAudioProcessorEditor::~SpectrumMatchFFTAudioProcessorEditor()
{
	stopTimer();
}

void SpectrumMatchFFTAudioProcessorEditor::timerCallback()
{
	if (m_displayFFTSize != m_audioProcessor.getFFTSize())
	{
		m_displayFFTSize = m_audioProcessor.getFFTSize();
		m_finalSpectrumComponent.setFFTSize(m_displayFFTSize);
		m_finalSpectrumComponent.setSampleRate(m_audioProcessor.getSampleRate());
		m_manualSpectrumComponent.setFFTSize(m_displayFFTSize);
		m_manualSpectrumComponent.setSampleRate(m_audioProcessor.getSampleRate());
		m_sharedEQCurveComponent.setFFTSize(m_displayFFTSize);
		m_sharedEQCurveComponent.setSampleRate(m_audioProcessor.getSampleRate());
	}

	const auto manualSpectrumRevision = m_audioProcessor.getManualSpectrumRevision();
	if (manualSpectrumRevision != m_manualSpectrumRevision)
	{
		std::vector<SpectrumMatchFFTAudioProcessor::ManualSpectrumPoint> manualPoints;
		ManualSpectrumFilterSettings manualFilterSettings;
		if (m_audioProcessor.copyManualSpectrumPoints(manualPoints, manualFilterSettings))
		{
			std::vector<ManualSpectrumCurveComponent::ControlPoint> controlPoints;
			controlPoints.reserve(manualPoints.size());
			for (const auto& point : manualPoints)
				controlPoints.push_back({ point.frequencyHz, point.gainDb, point.controlsFftBins, point.widthBins });
			m_manualSpectrumComponent.setControlPoints(controlPoints);
			m_manualSpectrumComponent.setFilterSettings({ manualFilterSettings.highPassFrequencyHz,
				manualFilterSettings.highPassSlopeDbPerOctave, manualFilterSettings.lowPassFrequencyHz,
				manualFilterSettings.lowPassSlopeDbPerOctave });
			m_manualSpectrumRevision = manualSpectrumRevision;
		}
	}
	else
	{
		std::vector<SpectrumMatchFFTAudioProcessor::ManualSpectrumPoint> manualPoints;
		const auto& controlPoints = m_manualSpectrumComponent.getControlPoints();
		manualPoints.reserve(controlPoints.size());
		for (const auto& point : controlPoints)
			manualPoints.push_back({ point.frequencyHz, point.gainDb, point.controlsFftBins, point.widthBins });
		const auto componentFilterSettings = m_manualSpectrumComponent.getFilterSettings();
		const ManualSpectrumFilterSettings filterSettings{ componentFilterSettings.highPassFrequencyHz,
			componentFilterSettings.highPassSlopeDbPerOctave, componentFilterSettings.lowPassFrequencyHz,
			componentFilterSettings.lowPassSlopeDbPerOctave };
		if (!m_audioProcessor.setManualSpectrumPoints(manualPoints, filterSettings))
		{
			jassertfalse;
			return;
		}
		m_manualSpectrumRevision = m_audioProcessor.getManualSpectrumRevision();
	}

	const auto sharedEQCurveRevision = m_audioProcessor.getSharedEQCurveRevision();
	if (sharedEQCurveRevision != m_sharedEQCurveRevision)
	{
		std::vector<SharedEQCurvePoint> sharedEQPoints;
		ManualSpectrumFilterSettings sharedFilterSettings;
		if (m_audioProcessor.copySharedEQCurvePoints(sharedEQPoints, sharedFilterSettings))
		{
			std::vector<ManualSpectrumCurveComponent::ControlPoint> controlPoints;
			controlPoints.reserve(sharedEQPoints.size());
			for (const auto& point : sharedEQPoints)
				controlPoints.push_back({ point.frequencyHz, point.gainDb, point.controlsFftBins, point.widthBins });
			m_sharedEQCurveComponent.setControlPoints(controlPoints);
			m_sharedEQCurveComponent.setFilterSettings({ sharedFilterSettings.highPassFrequencyHz,
				sharedFilterSettings.highPassSlopeDbPerOctave, sharedFilterSettings.lowPassFrequencyHz,
				sharedFilterSettings.lowPassSlopeDbPerOctave });
			m_audioProcessor.setSharedEQCurvePoints(sharedEQPoints, sharedFilterSettings);
			m_sharedEQCurveRevision = sharedEQCurveRevision;
		}
	}
	else
	{
		std::vector<SharedEQCurvePoint> sharedEQPoints;
		const auto& controlPoints = m_sharedEQCurveComponent.getControlPoints();
		sharedEQPoints.reserve(controlPoints.size());
		for (const auto& point : controlPoints)
			sharedEQPoints.push_back({ point.frequencyHz, point.gainDb, point.controlsFftBins, point.widthBins });
		const auto componentFilterSettings = m_sharedEQCurveComponent.getFilterSettings();
		const ManualSpectrumFilterSettings filterSettings{ componentFilterSettings.highPassFrequencyHz,
			componentFilterSettings.highPassSlopeDbPerOctave, componentFilterSettings.lowPassFrequencyHz,
			componentFilterSettings.lowPassSlopeDbPerOctave };
		if (!m_audioProcessor.setSharedEQCurvePoints(sharedEQPoints, filterSettings))
		{
			jassertfalse;
			return;
		}
		m_sharedEQCurveRevision = m_audioProcessor.getSharedEQCurveRevision();
	}

	if (!m_audioProcessor.copySummedFilterSpectrum(m_finalSpectrumView))
		return;

	if (m_finalSpectrumView.empty())
		m_finalSpectrumComponent.clearSpectrum();
	else
		m_finalSpectrumComponent.setSpectrum(m_finalSpectrumView);
}

void SpectrumMatchFFTAudioProcessorEditor::paint(juce::Graphics& graphics)
{
	graphics.fillAll(zazzGUI::Colors::darkColor);
}

void SpectrumMatchFFTAudioProcessorEditor::resized()
{
	const int pixelSize = getWidth() / SpectrumMatchFFTInstanceEditor::CANVAS_WIDTH;
	const int width = getWidth();
	
	const int pluginNameHeight = zazzGUI::PLUGIN_NAME_HEIGHT * pixelSize;
	const int spectrumMatchHeight = SpectrumMatchFFTInstanceEditor::CANVAS_HEIGHT * pixelSize;
	const int groupLabelHeight = zazzGUI::GROUP_LABEL_HEIGHT * pixelSize;
	const int spectrumHeight = zazzGUI::SPECTRUM_HEIGHT * pixelSize;
	const int sharedParamsHeight = SHARED_PARAMS_HEIGHT * pixelSize;

	const int column1 = 0;
	const int column2 = column1 + pluginNameHeight;
	const int column3 = column2 + spectrumMatchHeight + pixelSize;
	const int column4 = column3 + groupLabelHeight;
	const int column5 = column4 + spectrumHeight + pixelSize;

	m_pluginLabel.setSize(width, pluginNameHeight);
	m_tabs.setSize(width, spectrumMatchHeight);
	m_finalSpectrumGroupLabel.setSize(width, groupLabelHeight);
	m_finalSpectrumComponent.setSize(width - pixelSize - pixelSize, spectrumHeight);
	m_fftSizeLabel.setSize(pixelSize * 2, pixelSize);
	m_fftSizeComboBox.setSize(pixelSize * 3, pixelSize);

	m_pluginLabel.setTopLeftPosition(0, column1);
	m_tabs.setTopLeftPosition(0, column2);
	m_finalSpectrumGroupLabel.setTopLeftPosition(0, column3);
	m_finalSpectrumComponent.setTopLeftPosition(pixelSize, column4);
	m_fftSizeLabel.setTopRightPosition(width - pixelSize * 4, column5);
	m_fftSizeComboBox.setTopRightPosition(width - pixelSize, column5);
}