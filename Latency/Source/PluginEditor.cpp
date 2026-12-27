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
LatencyAudioProcessorEditor::LatencyAudioProcessorEditor (LatencyAudioProcessor& p, juce::AudioProcessorValueTreeState& vts)
    : AudioProcessorEditor (&p),
	audioProcessor (p),
	valueTreeState(vts),
	m_latencySlider(vts, LatencyAudioProcessor::m_parametersDescritpion[LatencyAudioProcessor::Parameters::Latency]),
	m_pluginLabel("zazz::Latency")
{	
	addAndMakeVisible(m_pluginLabel);

	addAndMakeVisible(m_latencySlider);

	m_latencySlider.onValueChange = [this](float latency)
	{
		audioProcessor.setLatencySamples(0.001f * latency * static_cast<float>(audioProcessor.getSampleRate()));
	};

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
}

LatencyAudioProcessorEditor::~LatencyAudioProcessorEditor()
{
}

//==============================================================================
void LatencyAudioProcessorEditor::paint (juce::Graphics& g)
{
	g.fillAll(zazzGUI::Colors::darkColor);
}

void LatencyAudioProcessorEditor::resized()
{
	const int width = getWidth();
	const int height = getHeight();

	const int pixelSize = width / CANVAS_WIDTH;
	const int pixelSize2 = pixelSize + pixelSize;
	const int pixelSize3 = pixelSize2 + pixelSize;
	const int pixelSize4 = pixelSize3 + pixelSize;

	// Set size
	m_pluginLabel.setSize(width, pixelSize2);

	m_latencySlider.setSize(pixelSize3, pixelSize4);

	//Set position
	const int row1 = 0;
	const int row2 = pixelSize2;

	const int column1 = 0;
	const int column2 = pixelSize2;

	m_pluginLabel.setTopLeftPosition(column1, row1);

	m_latencySlider.setTopLeftPosition	(column2, row2);
}