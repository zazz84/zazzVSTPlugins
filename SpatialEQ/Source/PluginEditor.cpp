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

//==============================================================================
SpatialEQNameAudioProcessorEditor::SpatialEQNameAudioProcessorEditor (SpatialEQNameAudioProcessor& p, juce::AudioProcessorValueTreeState& vts)
    : AudioProcessorEditor (&p),
	audioProcessor (p),
	valueTreeState(vts),
	m_leftRightSlider(vts, SpatialEQNameAudioProcessor::m_parametersDescritpion[SpatialEQNameAudioProcessor::Parameters::LeftRight]),
	m_frontBackSlider(vts, SpatialEQNameAudioProcessor::m_parametersDescritpion[SpatialEQNameAudioProcessor::Parameters::FrontBack]),
	m_distanceSlider(vts, SpatialEQNameAudioProcessor::m_parametersDescritpion[SpatialEQNameAudioProcessor::Parameters::Distance]),
	m_ITDButton(vts, "ITD"),
	m_behindListenerButton(vts, "Behind Listener"),
	m_headShadowButton(vts, "Head Shadow"),
	m_distanceAttenuationButton(vts, "Distance Attenuation"),
	m_volumeSlider(vts, SpatialEQNameAudioProcessor::m_parametersDescritpion[SpatialEQNameAudioProcessor::Parameters::Volume]),
	m_pluginLabel("zazz::SpatialEQ")
{	
	addAndMakeVisible(m_pluginLabel);
	
	addAndMakeVisible(m_panner2DComponent);
	
	addAndMakeVisible(m_leftRightSlider);
	addAndMakeVisible(m_frontBackSlider);
	addAndMakeVisible(m_distanceSlider);
	addAndMakeVisible(m_volumeSlider);

	addAndMakeVisible(m_ITDButton);
	addAndMakeVisible(m_behindListenerButton);
	addAndMakeVisible(m_headShadowButton);
	addAndMakeVisible(m_distanceAttenuationButton);

	setResizable(true, true);

	const int canvasWidth = CANVAS_WIDTH * 30;
	const int canvasHeight = CANVAS_HEIGHT * 30;

	setSize(canvasWidth, canvasHeight);

	if (auto* constrainer = getConstrainer())
	{
		constexpr int minScale = 50;		// percentage
		constexpr int maxScale = 200;		// percentage

		constrainer->setFixedAspectRatio((double)canvasWidth / (double)canvasHeight);
		constrainer->setSizeLimits(minScale * canvasWidth / 100, minScale * canvasHeight / 100, maxScale * canvasWidth / 100, maxScale * canvasHeight / 100);
	}

	m_panner2DComponent.onPositionChanged = [this](float lr, float fb)
	{
		m_leftRightSlider.setValue(lr, juce::sendNotification);
		m_frontBackSlider.setValue(fb, juce::sendNotification);

		const float dist = SpatialEQNameAudioProcessor::MAXIMUM_DISTANCE * std::sqrt(lr * lr + fb * fb);
		m_distanceSlider.setValue(dist, juce::sendNotification);
	};

	m_leftRightSlider.onValueChange = [this](float v)
	{
		const float lr = (float)m_leftRightSlider.getValue();
		const float fb = (float)m_frontBackSlider.getValue();
			
		m_panner2DComponent.setPosition(lr, fb);

		const float dist = SpatialEQNameAudioProcessor::MAXIMUM_DISTANCE * std::sqrt(lr * lr + fb * fb);
		m_distanceSlider.setValue(dist, juce::sendNotification);
	};

	m_frontBackSlider.onValueChange = [this](float v)
	{
		const float lr = (float)m_leftRightSlider.getValue();
		const float fb = (float)m_frontBackSlider.getValue();

		m_panner2DComponent.setPosition(lr, fb);

		const float dist = SpatialEQNameAudioProcessor::MAXIMUM_DISTANCE * std::sqrt(lr * lr + fb * fb);
		m_distanceSlider.setValue(dist, juce::sendNotification);
	};

	m_distanceSlider.onValueChange = [this](float d)
	{
		m_panner2DComponent.setDistance(d / SpatialEQNameAudioProcessor::MAXIMUM_DISTANCE); // Normalize distance to [0, 1] range
	};
}

SpatialEQNameAudioProcessorEditor::~SpatialEQNameAudioProcessorEditor()
{
}

//==============================================================================
void SpatialEQNameAudioProcessorEditor::paint (juce::Graphics& g)
{
	g.fillAll(darkColor);
}

void SpatialEQNameAudioProcessorEditor::resized()
{
	const int width = getWidth();
	const int height = getHeight();

	const int pixelSize = width / CANVAS_WIDTH;
	const int pixelSize2 = pixelSize + pixelSize;
	const int pixelSize3 = pixelSize2 + pixelSize;
	const int pixelSize4 = pixelSize3 + pixelSize;
	const int pannerSize = pixelSize * PANNER_SIZE;

	// Set size
	m_pluginLabel.setSize(width, pixelSize2);
	m_panner2DComponent.setSize(pannerSize, pannerSize);
	
	m_leftRightSlider.setSize(pixelSize3, pixelSize4);
	m_frontBackSlider.setSize(pixelSize3, pixelSize4);
	m_distanceSlider.setSize(pixelSize3, pixelSize4);
	m_volumeSlider.setSize(pixelSize3, pixelSize4);

	m_ITDButton.setSize(pixelSize3, pixelSize);
	m_behindListenerButton.setSize(pixelSize3, pixelSize);
	m_headShadowButton.setSize(pixelSize3, pixelSize);
	m_distanceAttenuationButton.setSize(pixelSize3, pixelSize);

	//Set position
	const int row1 = 0;
	const int row2 = row1 + pixelSize2;
	const int row3 = row2 + pannerSize;

	const int column1 = 0;
	const int column2 = column1 + pixelSize;
	const int column3 = column2 + pixelSize3;
	const int column4 = column3 + pixelSize3;
	const int column5 = column4 + pixelSize3;
	const int column6 = column5 + pixelSize3;

	m_pluginLabel.setTopLeftPosition(column1, row1);
	m_panner2DComponent.setTopLeftPosition(column2, row2);
	
	m_leftRightSlider.setTopLeftPosition (column2, row3);
	m_frontBackSlider.setTopLeftPosition  (column3, row3);
	m_distanceSlider.setTopLeftPosition	  (column4, row3);
	m_volumeSlider.setTopLeftPosition	  (column5, row3);

	m_ITDButton.setTopLeftPosition(column6, row3);
	m_behindListenerButton.setTopLeftPosition(column6, row3 + pixelSize);
	m_headShadowButton.setTopLeftPosition(column6, row3 + 2 * pixelSize);
	m_distanceAttenuationButton.setTopLeftPosition(column6, row3 + 3 * pixelSize);
}