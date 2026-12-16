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

const zazzGUI::RotarySlider::ParameterDescription SpatialEQNameAudioProcessor::m_parametersDescritpion[] =
{
    { "LeftRight",
      "",
      "LeftRight" },

    { "FrontBack",
      "",
      "FrontBack" },

    { "Distance",
      "",
      "Distance" },
    
    { "Volume",
      " dB",
      "Volume" }
};

const float SpatialEQNameAudioProcessor::MAXIMUM_DISTANCE = 10.0f;

//==============================================================================
SpatialEQNameAudioProcessor::SpatialEQNameAudioProcessor()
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

SpatialEQNameAudioProcessor::~SpatialEQNameAudioProcessor()
{
}

//==============================================================================
const juce::String SpatialEQNameAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool SpatialEQNameAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool SpatialEQNameAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool SpatialEQNameAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double SpatialEQNameAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int SpatialEQNameAudioProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int SpatialEQNameAudioProcessor::getCurrentProgram()
{
    return 0;
}

void SpatialEQNameAudioProcessor::setCurrentProgram (int index)
{
}

const juce::String SpatialEQNameAudioProcessor::getProgramName (int index)
{
    return {};
}

void SpatialEQNameAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
}

//==============================================================================
void SpatialEQNameAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
	const int sr = (int)sampleRate;

    for (size_t i = 0; i < N_CHANNELS; i++)
    {
        m_behindListenerFilter[i].init(sr);
        m_behindListenerFilter[i].setType(zazzDSP::BiquadFilter::Type::HighShelf);
        m_headShaddowFilter[i].init(sr);
        m_headShaddowFilter[i].setType(zazzDSP::BiquadFilter::Type::HighShelf);
        m_circularBuffer[i].init(256);
	}
}

void SpatialEQNameAudioProcessor::releaseResources()
{
	
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool SpatialEQNameAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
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

void SpatialEQNameAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
	juce::ScopedNoDenormals noDenormals;

    loadParameters();

	// Mics constants
	const auto channels = getTotalNumOutputChannels();
	const auto samples = buffer.getNumSamples();

	auto* leftChannelBuffer = buffer.getWritePointer(0);
	auto* rightChannelBuffer = buffer.getWritePointer(1);

    const bool m_IDTEnabled = static_cast<juce::AudioParameterBool*>(apvts.getParameter("ITD"))->get();
	const bool m_headShadowEnabled = static_cast<juce::AudioParameterBool*>(apvts.getParameter("Head Shadow"))->get();
	const bool m_behindListenerEnabled = static_cast<juce::AudioParameterBool*>(apvts.getParameter("Behind Listener"))->get();
	const bool m_distanceAttenuationEnabled = static_cast<juce::AudioParameterBool*>(apvts.getParameter("Distance Attenuation"))->get();

    // Make mono
    for (int sample = 0; sample < samples; sample++)
    {
        const float in = leftChannelBuffer[sample] + rightChannelBuffer[sample];
        leftChannelBuffer[sample] = in;
        rightChannelBuffer[sample] = in;
	}

    // Vector panning
    float pan = juce::jlimit(-1.0f, 1.0f, m_parameterValues[Parameters::LeftRight]);
    float front = std::abs(juce::jlimit(-1.0f, 1.0f, m_parameterValues[Parameters::FrontBack]) + 0.001f); // Add offset to handle when emitter is on listener position

    const float MINIMUM_ANGLE = m_IDTEnabled ? 0.5f : 0.0f;
    const float panningAngle = juce::jmap(0.5f * std::atan2(front, pan), 0.0f, zazzDSP::PI_HALF, MINIMUM_ANGLE, zazzDSP::PI_HALF - MINIMUM_ANGLE);

    const float leftGain = std::sin(panningAngle);
    const float rightGain = std::cos(panningAngle);

	for (int sample = 0; sample < samples; sample++)
	{
		// Read
		const float in = leftChannelBuffer[sample];
		
		//Out
		leftChannelBuffer[sample] = in * leftGain;
		rightChannelBuffer[sample] = in * rightGain;
	}

    // Emitter behing listener attenuation
    if (m_behindListenerEnabled)
    {
        const float behindListenerAngle = static_cast<float>(m_parameterValues[Parameters::FrontBack] < 0.0f) * (1.0f - (std::abs(std::atan2(front, pan) - zazzDSP::PI_HALF) / zazzDSP::PI_HALF));  // Normalized to [0, 1] range, maximum attenuation at 1

        static constexpr float MINIMUM_HIGH_SHELF_GAIN = -9.0f;
        static constexpr float HIGH_SHELF_FREQUENCY = 6000.0f;
        static constexpr float MINIMUM_GAIN = 0.7f;             // -3dB          

        auto& leftChannelHighShelfFilter = m_behindListenerFilter[0];
        auto& rightChannelHighShelfFilter = m_behindListenerFilter[1];

        leftChannelHighShelfFilter.set(HIGH_SHELF_FREQUENCY, 0.3f, MINIMUM_HIGH_SHELF_GAIN * behindListenerAngle);
        rightChannelHighShelfFilter.set(HIGH_SHELF_FREQUENCY, 0.3f, MINIMUM_HIGH_SHELF_GAIN * behindListenerAngle);

		const float gain = juce::jmap(behindListenerAngle, 0.0f, 1.0f, 1.0f, MINIMUM_GAIN);

        for (int sample = 0; sample < samples; sample++)
        {
            leftChannelBuffer[sample] = gain * leftChannelHighShelfFilter.process(leftChannelBuffer[sample]);
            rightChannelBuffer[sample] = gain * rightChannelHighShelfFilter.process(rightChannelBuffer[sample]);
        }
    }
    

	// Head shaddow attenuation
    if (m_headShadowEnabled)
    {
        const float headShadowAngle = std::atan2(front, pan); // 0.0f is right, PI is left

        static constexpr float DIRECT_GAIN = 3.0f;
        static constexpr float SHADOW_GAIN = -9.0f;
        static constexpr float SHADOW_FILTER_FREQUENCY = 4000.0f;

        const float rightEarGain = juce::jmap(headShadowAngle, 0.0f, zazzDSP::PI, DIRECT_GAIN, SHADOW_GAIN);
        const float leftEarGain = juce::jmap(headShadowAngle, 0.0f, zazzDSP::PI, SHADOW_GAIN, DIRECT_GAIN);

        auto& leftChannelHeadShaddowFilter = m_headShaddowFilter[0];
        auto& rightChannelHeadShaddowFilter = m_headShaddowFilter[1];

        leftChannelHeadShaddowFilter.set(SHADOW_FILTER_FREQUENCY, 0.7f, leftEarGain);
        rightChannelHeadShaddowFilter.set(SHADOW_FILTER_FREQUENCY, 0.7f, rightEarGain);

        for (int sample = 0; sample < samples; sample++)
        {
            leftChannelBuffer[sample] = leftChannelHeadShaddowFilter.process(leftChannelBuffer[sample]);
            rightChannelBuffer[sample] = rightChannelHeadShaddowFilter.process(rightChannelBuffer[sample]);
        }
    }

	// ITD (Interaural Time Difference) delay
    if (m_IDTEnabled)
    {
        float leftDelay = 0.0f;
        float rightDelay = 0.0f;

        calculateDelays(leftDelay, rightDelay);

        DBG("Left Delay: " << leftDelay << ", Right Delay: " << rightDelay);

        auto& leftChannelCircularBuffer = m_circularBuffer[0];
        auto& rightChannelCircularBuffer = m_circularBuffer[1];

        for (int sample = 0; sample < samples; sample++)
        {
            leftChannelCircularBuffer.write(leftChannelBuffer[sample]);
            rightChannelCircularBuffer.write(rightChannelBuffer[sample]);

            leftChannelBuffer[sample] = leftChannelCircularBuffer.readDelay(leftDelay);
            rightChannelBuffer[sample] = rightChannelCircularBuffer.readDelay(rightDelay);
        }
    }

	// Distance attenuation
    if (m_distanceAttenuationEnabled)
    {
        const float distance = juce::jlimit(1.0f, MAXIMUM_DISTANCE, m_parameterValues[Parameters::Distance]);
        const float distanceGain = 1.0f / distance; // Simple inverse distance law
        for (int sample = 0; sample < samples; sample++)
        {
            leftChannelBuffer[sample] *= distanceGain;
            rightChannelBuffer[sample] *= distanceGain;
        }
	}
    
	buffer.applyGain(juce::Decibels::decibelsToGain(m_parameterValues[Parameters::Volume]));
}

//==============================================================================
bool SpatialEQNameAudioProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* SpatialEQNameAudioProcessor::createEditor()
{
    return new SpatialEQNameAudioProcessorEditor (*this, apvts);
}

//==============================================================================
void SpatialEQNameAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{	
	auto state = apvts.copyState();
	std::unique_ptr<juce::XmlElement> xml(state.createXml());
	copyXmlToBinary(*xml, destData);
}

void SpatialEQNameAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
	std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));

	if (xmlState.get() != nullptr)
		if (xmlState->hasTagName(apvts.state.getType()))
			apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessorValueTreeState::ParameterLayout SpatialEQNameAudioProcessor::createParameterLayout()
{
	APVTS::ParameterLayout layout;

	using namespace juce;

	layout.add(std::make_unique<juce::AudioParameterFloat>(m_parametersDescritpion[Parameters::LeftRight].paramName, m_parametersDescritpion[Parameters::LeftRight].paramName, NormalisableRange<float>( -1.0f,  1.0f,  0.01f, 1.0f),  0.0f));
	layout.add(std::make_unique<juce::AudioParameterFloat>(m_parametersDescritpion[Parameters::FrontBack].paramName, m_parametersDescritpion[Parameters::FrontBack].paramName, NormalisableRange<float>( -1.0f,  1.0f,  0.01f, 1.0f),  0.0f));
	layout.add(std::make_unique<juce::AudioParameterFloat>(m_parametersDescritpion[Parameters::Distance].paramName, m_parametersDescritpion[Parameters::Distance].paramName, NormalisableRange<float>( 0.0f, MAXIMUM_DISTANCE,  0.1f, 1.0f),  0.0f));
	layout.add(std::make_unique<juce::AudioParameterFloat>(m_parametersDescritpion[Parameters::Volume].paramName, m_parametersDescritpion[Parameters::Volume].paramName, NormalisableRange<float>( -18.0f,  18.0f,  0.1f, 1.0f),  0.0f));

    layout.add(std::make_unique<juce::AudioParameterBool>("ITD", "ITD", true));
    layout.add(std::make_unique<juce::AudioParameterBool>("Behind Listener", "Behind Listener", true));
    layout.add(std::make_unique<juce::AudioParameterBool>("Head Shadow", "Head Shadow", true));
    layout.add(std::make_unique<juce::AudioParameterBool>("Distance Attenuation", "Distance Attenuation", false));

	return layout;
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SpatialEQNameAudioProcessor();
}
