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

const std::string SpectrumMatchFFTAudioProcessor::paramsNames[] = { "LP", "HP", "Shift", "Resolution", "Blend", "Ammount", "Volume" };
const std::string SpectrumMatchFFTAudioProcessor::labelNames[] = { "LP", "HP", "Shift", "Resolution", "Blend", "Ammount", "Volume" };
const std::string SpectrumMatchFFTAudioProcessor::paramsUnitNames[] = { " Hz", "Hz", "", " st", "", " %", " dB" };

//==============================================================================
SpectrumMatchFFTAudioProcessor::SpectrumMatchFFTAudioProcessor()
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
        m_parameters[i] = apvts.getRawParameterValue(paramsNames[i]);
    }

	m_learnSpectrumButtons[static_cast<size_t>(SpectrumSlot::SourceA)] = static_cast<juce::AudioParameterBool*>(apvts.getParameter("Learn Source"));
	m_learnSpectrumButtons[static_cast<size_t>(SpectrumSlot::SourceB)] = static_cast<juce::AudioParameterBool*>(apvts.getParameter("Learn Source B"));
	m_learnSpectrumButtons[static_cast<size_t>(SpectrumSlot::SourceC)] = static_cast<juce::AudioParameterBool*>(apvts.getParameter("Learn Source C"));
	m_learnSpectrumButtons[static_cast<size_t>(SpectrumSlot::Target)] = static_cast<juce::AudioParameterBool*>(apvts.getParameter("Learn Target"));

	for (auto& spectrum : m_spectrums)
		spectrum.reserve(m_spectrumBinCapacity);
}

SpectrumMatchFFTAudioProcessor::~SpectrumMatchFFTAudioProcessor()
{
}

//==============================================================================
const juce::String SpectrumMatchFFTAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool SpectrumMatchFFTAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool SpectrumMatchFFTAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool SpectrumMatchFFTAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double SpectrumMatchFFTAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int SpectrumMatchFFTAudioProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int SpectrumMatchFFTAudioProcessor::getCurrentProgram()
{
    return 0;
}

void SpectrumMatchFFTAudioProcessor::setCurrentProgram (int index)
{
}

const juce::String SpectrumMatchFFTAudioProcessor::getProgramName (int index)
{
    return {};
}

void SpectrumMatchFFTAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
}

//==============================================================================
void SpectrumMatchFFTAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
	setLatencySamples(m_spectrumDetectors[static_cast<size_t>(SpectrumSlot::SourceA)][0].getLatencyInSamples());

	const int sr = (int)sampleRate;

	for (auto& detectors : m_spectrumDetectors)
	{
		for (auto& detector : detectors)
		{
			detector.reset();
		}
	}

	for (size_t channel = 0; channel < N_CHANNELS; channel++)
	{
		m_spectrumApply[channel].init(sr);
	}

	for (int i = 0; i < Parameters::COUNT; i++)
	{
		m_parametersValues[i] = m_parameters[i]->load();
	}

	for (size_t slotIndex = 0; slotIndex < m_spectrums.size(); ++slotIndex)
	{
		auto slot = static_cast<SpectrumSlot>(slotIndex);
		
		loadSpectrum(slot);

		if (!m_spectrums[slotIndex].empty())
		{
			updateRuntimeSpectrum(slot, m_parametersValues[Parameters::FrequencyShift], m_parametersValues[Parameters::Resolution]);
		}
	}

	updateFilterSpectrum(m_parametersValues[Parameters::Ammount], m_parametersValues[Parameters::HighPassFilter], m_parametersValues[Parameters::LowPassFilter], m_parametersValues[Parameters::Blend]);

	publishSpectrumSnapshots();
}

void SpectrumMatchFFTAudioProcessor::releaseResources()
{
	for (size_t channel = 0; channel < N_CHANNELS; channel++)
	{
		m_spectrumApply[channel].reset();
	}
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool SpectrumMatchFFTAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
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

void SpectrumMatchFFTAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
	juce::ScopedNoDenormals noDenormals;

	auto& sourceSpectrumA = m_spectrums[static_cast<size_t>(SpectrumSlot::SourceA)];
	auto& sourceSpectrumB = m_spectrums[static_cast<size_t>(SpectrumSlot::SourceB)];
	auto& sourceSpectrumC = m_spectrums[static_cast<size_t>(SpectrumSlot::SourceC)];
	auto& targetSpectrum = m_spectrums[static_cast<size_t>(SpectrumSlot::Target)];

	// Get all parameters
    std::array<float, Parameters::COUNT> parametersValues;
    for (int i = 0; i < Parameters::COUNT; i++)
    {
        parametersValues[i] = m_parameters[i]->load();
    }
	
	const auto gain = juce::Decibels::decibelsToGain(parametersValues[Parameters::Volume]);

	// Mics constants
	const auto channels = getTotalNumOutputChannels();
	const auto samples = buffer.getNumSamples();
	std::array<bool, static_cast<size_t>(SpectrumSlot::COUNT)> spectrumChanged{};

	//==============================================================================
	// Consume clear requests posted by the editor. The atomic exchange handles each request once;
	// clear the processor-owned input/runtime data here so it is never modified concurrently by the UI.
	// The associated APVTS property is also removed so a cleared spectrum is not restored with the project.
	for (size_t slotIndex = 0; slotIndex < m_clearSpectrumFlags.size(); ++slotIndex)
	{
		if (!m_clearSpectrumFlags[slotIndex].exchange(false))
			continue;

		const auto slot = static_cast<SpectrumSlot>(slotIndex);
		apvts.state.removeProperty(getSpectrumPropertyName(slot), nullptr);
		m_spectrums[slotIndex].clear();
		spectrumChanged[slotIndex] = true;
		m_runtimeSpectrums[slotIndex].clear();
		m_filterSpectrumRuntime.clear();
	}

	//==============================================================================
	// JSON parsing and file selection happen on the editor thread. The editor publishes each validated
	// array to its fixed-size mailbox and sets the matching bit; consume only signaled mailboxes here,
	// then mark the derived runtime data dirty so it is rebuilt below. No chooser or file I/O runs here.
	const auto pendingSpectrumLoads = m_pendingSpectrumLoadFlags.exchange(0, std::memory_order_acquire);
	for (size_t slotIndex = 0; slotIndex < m_spectrumLoadMailboxes.size(); ++slotIndex)
	{
		if ((pendingSpectrumLoads & (1u << slotIndex)) != 0 && m_spectrumLoadMailboxes[slotIndex].consume(m_spectrums[slotIndex]))
		{
			m_runtimeSpectrums[slotIndex].clear();
			spectrumChanged[slotIndex] = true;
			m_filterSpectrumRuntime.clear();
		}
	}

	//==============================================================================
	// Learn each spectrum and store it when learning transitions from enabled to disabled.
	for (size_t slotIndex = 0; slotIndex < m_learnSpectrumButtons.size(); ++slotIndex)
	{
		const auto slot = static_cast<SpectrumSlot>(slotIndex);
		const bool isLearning = m_learnSpectrumButtons[slotIndex]->get();

		if (isLearning)
		{
			for (int channel = 0; channel < channels; ++channel)
			{
				auto* channelBuffer = buffer.getWritePointer(channel);
				auto& spectrumDetect = m_spectrumDetectors[slotIndex][channel];

				for (int sample = 0; sample < samples; ++sample)
					spectrumDetect.processSample(channelBuffer[sample], false);
			}
		}

		if (!isLearning && m_learnSpectrumLast[slotIndex])
		{
			storeSpectrum(slot);
			spectrumChanged[slotIndex] = true;
		}

		m_learnSpectrumLast[slotIndex] = isLearning;
	}

	//==============================================================================
	// Prepare runtime spectrums
	const bool frequencyShiftChanged = parametersValues[Parameters::FrequencyShift] != m_parametersValues[Parameters::FrequencyShift];
	const bool resolutionChanged = parametersValues[Parameters::Resolution] != m_parametersValues[Parameters::Resolution];
	for (size_t slotIndex = 0; slotIndex < m_spectrums.size(); ++slotIndex)
	{
		const auto slot = static_cast<SpectrumSlot>(slotIndex);
		const bool slotParametersChanged = resolutionChanged ||
			(slot != SpectrumSlot::Target && frequencyShiftChanged);

		if (!m_spectrums[slotIndex].empty() && (slotParametersChanged || spectrumChanged[slotIndex]))
		{
			updateRuntimeSpectrum(slot, parametersValues[Parameters::FrequencyShift], parametersValues[Parameters::Resolution]);
			spectrumChanged[slotIndex] = true;
		}
	}

	const bool anySpectrumChanged = std::any_of(spectrumChanged.begin(), spectrumChanged.end(), [](bool changed) { return changed; });
	if (!m_runtimeSpectrums[static_cast<size_t>(SpectrumSlot::SourceA)].empty() &&
		!m_runtimeSpectrums[static_cast<size_t>(SpectrumSlot::Target)].empty() &&
		(parametersValues[Parameters::Ammount] != m_parametersValues[Parameters::Ammount] ||
		parametersValues[Parameters::Blend] != m_parametersValues[Parameters::Blend] ||
		parametersValues[Parameters::HighPassFilter] != m_parametersValues[Parameters::HighPassFilter] ||
		parametersValues[Parameters::LowPassFilter] != m_parametersValues[Parameters::LowPassFilter] ||
		anySpectrumChanged))
	{
		updateFilterSpectrum(parametersValues[Parameters::Ammount], parametersValues[Parameters::HighPassFilter], parametersValues[Parameters::LowPassFilter], parametersValues[Parameters::Blend]);
	}

	//==============================================================================
	// Apply filter
	if (!m_filterSpectrumRuntime.empty())
	{
		for (int channel = 0; channel < channels; channel++)
		{
			// Channel pointer
			auto* channelBuffer = buffer.getWritePointer(channel);
			auto& spectrumApply = m_spectrumApply[channel];

			spectrumApply.set(m_filterSpectrumRuntime);

			for (int sample = 0; sample < samples; sample++)
			{
				channelBuffer[sample] = spectrumApply.processSample(channelBuffer[sample], false);
			}
		}
	}

	buffer.applyGain(gain);

	if (anySpectrumChanged)
		publishSpectrumSnapshots();

	// Store parameters
	std::copy(std::begin(parametersValues), std::end(parametersValues), std::begin(m_parametersValues));
}

//==============================================================================
bool SpectrumMatchFFTAudioProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* SpectrumMatchFFTAudioProcessor::createEditor()
{
    return new SpectrumMatchFFTAudioProcessorEditor (*this, apvts);
}

//==============================================================================
void SpectrumMatchFFTAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{	
	auto state = apvts.copyState();
	std::unique_ptr<juce::XmlElement> xml(state.createXml());
	copyXmlToBinary(*xml, destData);
}

void SpectrumMatchFFTAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
	std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));

	if (xmlState.get() != nullptr)
		if (xmlState->hasTagName(apvts.state.getType()))
			apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessorValueTreeState::ParameterLayout SpectrumMatchFFTAudioProcessor::createParameterLayout()
{
	APVTS::ParameterLayout layout;

	using namespace juce;

	layout.add(std::make_unique<juce::AudioParameterFloat>(paramsNames[Parameters::HighPassFilter], paramsNames[Parameters::HighPassFilter], NormalisableRange<float>( 20.0f, 660.0f, 1.0f, 0.45f), 20.0f));
	layout.add(std::make_unique<juce::AudioParameterFloat>(paramsNames[Parameters::LowPassFilter], paramsNames[Parameters::LowPassFilter], NormalisableRange<float>( 660.0f, 20000.0f, 1.0f, 0.45f), 20000.0f));
	layout.add(std::make_unique<juce::AudioParameterFloat>(paramsNames[Parameters::FrequencyShift], paramsNames[Parameters::FrequencyShift], NormalisableRange<float>( 0.25f, 4.0f,  0.01f, 0.45f), 1.0f));
	layout.add(std::make_unique<juce::AudioParameterFloat>(paramsNames[Parameters::Resolution], paramsNames[Parameters::Resolution], NormalisableRange<float>( 1.0f, 12.0f, 1.0f, 1.0f), 1.0f));
	layout.add(std::make_unique<juce::AudioParameterFloat>(paramsNames[Parameters::Blend], paramsNames[Parameters::Blend], NormalisableRange<float>( -100.0f, 200.0f, 1.0f, 1.0f), 0.0f));
	layout.add(std::make_unique<juce::AudioParameterFloat>(paramsNames[Parameters::Ammount], paramsNames[Parameters::Ammount], NormalisableRange<float>( -200.0f, 200.0f,  1.0f, 1.0f), 100.0f));
	layout.add(std::make_unique<juce::AudioParameterFloat>(paramsNames[Parameters::Volume], paramsNames[Parameters::Volume], NormalisableRange<float>( -18.0f,  18.0f,  0.1f, 1.0f),  0.0f));

	layout.add(std::make_unique<juce::AudioParameterBool>("Learn Source", "Learn Source", false));
	layout.add(std::make_unique<juce::AudioParameterBool>("Learn Source B", "Learn Source B", false));
	layout.add(std::make_unique<juce::AudioParameterBool>("Learn Source C", "Learn Source C", false));
	layout.add(std::make_unique<juce::AudioParameterBool>("Learn Target", "Learn Target", false));

	layout.add(std::make_unique<juce::AudioParameterBool>("A", "A", true));
	layout.add(std::make_unique<juce::AudioParameterBool>("B", "B", true));
	layout.add(std::make_unique<juce::AudioParameterBool>("C", "C", true));
	layout.add(std::make_unique<juce::AudioParameterBool>("T", "T", true));

	return layout;
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SpectrumMatchFFTAudioProcessor();
}
