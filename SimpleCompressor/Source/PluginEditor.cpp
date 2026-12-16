#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
SimpleCompressorAudioProcessorEditor::SimpleCompressorAudioProcessorEditor (SimpleCompressorAudioProcessor& p, juce::AudioProcessorValueTreeState& vts)
    : AudioProcessorEditor(&p),
	audioProcessor(p),
	valueTreeState(vts),
	m_thresholdSlider(vts, SimpleCompressorAudioProcessor::m_parametersDescritpion[SimpleCompressorAudioProcessor::Parameters::Threshold]),
	m_attackSlider(vts, SimpleCompressorAudioProcessor::m_parametersDescritpion[SimpleCompressorAudioProcessor::Parameters::Attack]),
	m_releaseSlider(vts, SimpleCompressorAudioProcessor::m_parametersDescritpion[SimpleCompressorAudioProcessor::Parameters::Release]),
	m_volumeSlider(vts, SimpleCompressorAudioProcessor::m_parametersDescritpion[SimpleCompressorAudioProcessor::Parameters::Volume]),
	m_pluginLabel("zazz::SimpleCompressor")
{	
	addAndMakeVisible(m_pluginLabel);

	addAndMakeVisible(m_thresholdSlider);
	addAndMakeVisible(m_attackSlider);
	addAndMakeVisible(m_releaseSlider);
	addAndMakeVisible(m_volumeSlider);

	addAndMakeVisible(m_gainReductionMeter);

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

	startTimerHz(30);
	m_gainReductionMeter.setGainReductionMinMax(0.0f, 16.0f);
	audioProcessor.isEditorOpen(true);
}

SimpleCompressorAudioProcessorEditor::~SimpleCompressorAudioProcessorEditor()
{
	audioProcessor.isEditorOpen(false);
	stopTimer();
}

//==============================================================================
void SimpleCompressorAudioProcessorEditor::timerCallback()
{
	m_gainReductionMeter.setGainReduction(audioProcessor.getGainReduction());
	m_gainReductionMeter.repaint();
}

void SimpleCompressorAudioProcessorEditor::paint (juce::Graphics& g)
{
	g.fillAll(zazzGUI::Colors::darkColor);
}

void SimpleCompressorAudioProcessorEditor::resized()
{
	const int width = getWidth();
	//const int height = getHeight();

	const int pixelSize = width / CANVAS_WIDTH;
	const int pixelSize2 = pixelSize + pixelSize;
	const int pixelSize3 = pixelSize2 + pixelSize;
	const int pixelSize4 = pixelSize3 + pixelSize;

	// Set size
	m_pluginLabel.setSize(width, pixelSize2);

	m_thresholdSlider.setSize(pixelSize3, pixelSize4);
	m_attackSlider.setSize(pixelSize3, pixelSize4);
	m_releaseSlider.setSize(pixelSize3, pixelSize4);
	m_volumeSlider.setSize(pixelSize3, pixelSize4);

	m_gainReductionMeter.setSize(pixelSize2, pixelSize4 + pixelSize4);

	//Set position
	const int row1 = 0;
	const int row2 = row1 + pixelSize2;
	const int row3 = row2 + pixelSize4;

	const int column1 = 0;
	const int column2 = column1 + pixelSize;
	const int column3 = column2 + pixelSize;
	const int column4 = column3 + pixelSize3;
	const int column5 = column4 + pixelSize;
	const int column6 = column5 + pixelSize3;

	m_pluginLabel.setTopLeftPosition(column1, row1);

	m_thresholdSlider.setTopLeftPosition(column3, row2);
	m_volumeSlider.setTopLeftPosition(column4, row2);
	m_attackSlider.setTopLeftPosition(column3, row3);
	m_releaseSlider.setTopLeftPosition(column4, row3);

	m_gainReductionMeter.setTopLeftPosition(column6, row2);
}