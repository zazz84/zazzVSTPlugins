/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <immintrin.h>

//==============================================================================

const zazzGUI::RotarySlider::ParameterDescription SimpleCompressorAudioProcessor::m_parametersDescritpion[] =
{
	{ "Threshold",
	  " dB",
	  "Threshold" },

	{ "Attack",
	  " ms",
	  "Attack" },

	{ "Release",
	  " ms",
	  "Release" },

	{ "Volume",
	  " dB",
	  "Volume" }
};

//==============================================================================
SimpleCompressorAudioProcessor::SimpleCompressorAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       )
#endif
{
	for (int i = 0; i < Parameters::COUNT; i++)
	{
		m_parameters[i] = apvts.getRawParameterValue(m_parametersDescritpion[i].paramName);
	}
}

SimpleCompressorAudioProcessor::~SimpleCompressorAudioProcessor()
{
}

//==============================================================================
const juce::String SimpleCompressorAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool SimpleCompressorAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool SimpleCompressorAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool SimpleCompressorAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double SimpleCompressorAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int SimpleCompressorAudioProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int SimpleCompressorAudioProcessor::getCurrentProgram()
{
    return 0;
}

void SimpleCompressorAudioProcessor::setCurrentProgram (int index)
{
}

const juce::String SimpleCompressorAudioProcessor::getProgramName (int index)
{
    return {};
}

void SimpleCompressorAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
}

//==============================================================================
void SimpleCompressorAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
	const int sr = (int)sampleRate;

	for (int i = 0; i < N_CHANNELS; i++)
	{
		m_compressor[i].init(sr);
	}
}

void SimpleCompressorAudioProcessor::releaseResources()
{
	
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool SimpleCompressorAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    // Some plugin hosts, such as certain GarageBand versions, will only
    // load plugins that support stereo bus layouts.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}
#endif

void SimpleCompressorAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
	juce::ScopedNoDenormals noDenormals;

	const bool parametersChanged = loadParameters();

	// Mics constants
	const auto channels = static_cast<unsigned int>(getTotalNumOutputChannels());
	const auto samples = static_cast<unsigned int>(buffer.getNumSamples());
	const auto inGain = juce::Decibels::decibelsToGain(-20.0f - m_parameterValues[Parameters::Threshold]);
	const auto outGain = juce::Decibels::decibelsToGain(m_parameterValues[Parameters::Volume]) / inGain;

	buffer.applyGain(inGain);

	for (unsigned int channel = 0u; channel < channels; channel++)
	{
		// Channel pointer
		auto* channelBuffer = buffer.getWritePointer(channel);
		auto& compressor = m_compressor[channel];

		if (parametersChanged)
		{
			compressor.set(m_parameterValues[Parameters::Attack], m_parameterValues[Parameters::Release]);
		}

		if (m_editorIsOpen.load())
		{
			for (unsigned int sample = 0u; sample < samples; sample++)
			{
				// Read
				float& in = channelBuffer[sample];

				// Writte
				in = outGain * compressor.processWithGainReduction(in);
			}

			m_compressionMultiplier = std::min(m_compressionMultiplier, compressor.getCompressionMultiplier());
		}
		else
		{
			for (unsigned int sample = 0u; sample < samples; sample++)
			{
				// Read
				float& in = channelBuffer[sample];

				// Writte
				in = outGain * compressor.process(in);
			}
		}
		
	}
}

//==============================================================================
bool SimpleCompressorAudioProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* SimpleCompressorAudioProcessor::createEditor()
{
    return new SimpleCompressorAudioProcessorEditor (*this, apvts);
}

//==============================================================================
void SimpleCompressorAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{	
	auto state = apvts.copyState();
	std::unique_ptr<juce::XmlElement> xml(state.createXml());
	copyXmlToBinary(*xml, destData);
}

void SimpleCompressorAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
	std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));

	if (xmlState.get() != nullptr)
		if (xmlState->hasTagName(apvts.state.getType()))
			apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessorValueTreeState::ParameterLayout SimpleCompressorAudioProcessor::createParameterLayout()
{
	APVTS::ParameterLayout layout;

	using namespace juce;

	layout.add(std::make_unique<juce::AudioParameterFloat>(m_parametersDescritpion[Parameters::Threshold].paramName, m_parametersDescritpion[Parameters::Threshold].paramName, NormalisableRange<float>(-40.0f, 0.0f, 1.0f, 1.0f), -20.0f));
	layout.add(std::make_unique<juce::AudioParameterFloat>(m_parametersDescritpion[Parameters::Attack].paramName, m_parametersDescritpion[Parameters::Attack].paramName, NormalisableRange<float>( 1.0f, 100.0f, 1.0f, 0.5f), 10.0f));
	layout.add(std::make_unique<juce::AudioParameterFloat>(m_parametersDescritpion[Parameters::Release].paramName, m_parametersDescritpion[Parameters::Release].paramName, NormalisableRange<float>( 5.0f, 400.0f, 1.0f, 0.5f), 100.0f));
	layout.add(std::make_unique<juce::AudioParameterFloat>(m_parametersDescritpion[Parameters::Volume].paramName, m_parametersDescritpion[Parameters::Volume].paramName, NormalisableRange<float>( -18.0f, 18.0f, 0.1f, 1.0f), 0.0f));

	return layout;
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SimpleCompressorAudioProcessor();
}
