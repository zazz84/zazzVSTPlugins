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
SpectrumMatchFFTAudioProcessor::SpectrumMatchFFTAudioProcessor(size_t matchInstanceCount)
#ifndef JucePlugin_PreferredChannelConfigurations
	 : AudioProcessor (BusesProperties()
					  #if ! JucePlugin_IsMidiEffect
					   #if ! JucePlugin_IsSynth
						.withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
					   #endif
						.withOutput ("Output", juce::AudioChannelSet::stereo(), true)
					  #endif
						),
	   m_numMatchInstances(std::max<size_t>(1, matchInstanceCount)),
	   apvts(*this, nullptr, "Parameters", createParameterLayout(m_numMatchInstances))
#else
	 : m_numMatchInstances(std::max<size_t>(1, matchInstanceCount)),
	   apvts(*this, nullptr, "Parameters", createParameterLayout(m_numMatchInstances))
#endif
{
	jassert(matchInstanceCount > 0);
	m_spectrumMatchFFT.reserve(m_numMatchInstances);
	for (size_t instanceIndex = 0; instanceIndex < m_numMatchInstances; ++instanceIndex)
		m_spectrumMatchFFT.push_back(std::make_unique<zazzDSP::SpectrumMatchFFT>(
			zazzDSP::SpectrumMatchFFT::defaultFFTSize, apvts.state, instanceIndex));
	m_learnSpectrumButtons.resize(m_numMatchInstances);
	m_parameters.resize(m_numMatchInstances);

	for (size_t instanceIndex = 0; instanceIndex < m_numMatchInstances; ++instanceIndex)
	{
		for (int parameter = 0; parameter < Parameters::COUNT; ++parameter)
			m_parameters[instanceIndex][parameter] = apvts.getRawParameterValue(getParameterID(static_cast<Parameters>(parameter), instanceIndex));

		for (size_t slotIndex = 0; slotIndex < zazzDSP::SpectrumMatchFFT::slotCount; ++slotIndex)
		{
			const auto slot = static_cast<SpectrumSlot>(slotIndex);
			m_learnSpectrumButtons[instanceIndex][slotIndex] = static_cast<juce::AudioParameterBool*>(
				apvts.getParameter(getLearnParameterID(slot, instanceIndex)));
		}
	}
	m_summedFilterSpectrum.resize(static_cast<size_t>(zazzDSP::SpectrumMatchFFT::defaultFFTSize / 2 + 1));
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
	setLatencySamples(m_spectrumMatchFFT.front()->getLatencyInSamples());

	const int sr = static_cast<int>(sampleRate);
	for (auto& spectrumApply : m_spectrumApply)
		spectrumApply.init(sr);

	for (size_t instanceIndex = 0; instanceIndex < m_spectrumMatchFFT.size(); ++instanceIndex)
	{
		auto& spectrumProcessor = *m_spectrumMatchFFT[instanceIndex];
		spectrumProcessor.prepare(sampleRate);
		spectrumProcessor.loadSpectrumsFromState();
		const auto value = [this, instanceIndex](Parameters parameter)
		{
			return m_parameters[instanceIndex][parameter]->load();
		};
		spectrumProcessor.update(value(Parameters::FrequencyShift), value(Parameters::Resolution),
			value(Parameters::Ammount), value(Parameters::HighPassFilter), value(Parameters::LowPassFilter),
			value(Parameters::Blend), value(Parameters::Volume));
	}
}

void SpectrumMatchFFTAudioProcessor::releaseResources()
{
	for (auto& spectrumApply : m_spectrumApply)
		spectrumApply.reset();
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
	const auto channels = getTotalNumOutputChannels();
	const auto samples = buffer.getNumSamples();
	bool anySpectrumChanged = false;

	for (size_t instanceIndex = 0; instanceIndex < m_spectrumMatchFFT.size(); ++instanceIndex)
	{
		std::array<bool, static_cast<size_t>(SpectrumSlot::COUNT)> learningStates{};
		for (size_t slotIndex = 0; slotIndex < learningStates.size(); ++slotIndex)
			learningStates[slotIndex] = m_learnSpectrumButtons[instanceIndex][slotIndex]->get();

		auto& spectrumProcessor = *m_spectrumMatchFFT[instanceIndex];
		const auto learned = spectrumProcessor.processLearningBlock(buffer, learningStates);
		anySpectrumChanged = std::any_of(learned.begin(), learned.end(), [](bool changed) { return changed; }) || anySpectrumChanged;
		const auto value = [this, instanceIndex](Parameters parameter)
		{
			return m_parameters[instanceIndex][parameter]->load();
		};
		anySpectrumChanged = spectrumProcessor.update(value(Parameters::FrequencyShift), value(Parameters::Resolution),
			value(Parameters::Ammount), value(Parameters::HighPassFilter), value(Parameters::LowPassFilter),
			value(Parameters::Blend), value(Parameters::Volume)) || anySpectrumChanged;
	}

	std::fill(m_summedFilterSpectrum.begin(), m_summedFilterSpectrum.end(), 0.0f);
	bool hasFilterSpectrum = false;
	for (const auto& spectrumProcessor : m_spectrumMatchFFT)
	{
		const auto& filterSpectrum = spectrumProcessor->getFilterSpectrumRuntime();
		if (filterSpectrum.empty())
			continue;

		hasFilterSpectrum = true;
		for (size_t bin = 0; bin < filterSpectrum.size(); ++bin)
			m_summedFilterSpectrum[bin] += filterSpectrum[bin];
	}

	m_summedFilterSpectrumSnapshotSequence.fetch_add(1, std::memory_order_acq_rel);
	const size_t snapshotSize = hasFilterSpectrum ? m_summedFilterSpectrum.size() : 0;
	for (size_t bin = 0; bin < snapshotSize; ++bin)
		m_summedFilterSpectrumSnapshot[bin].store(m_summedFilterSpectrum[bin], std::memory_order_relaxed);
	m_summedFilterSpectrumSnapshotSize.store(snapshotSize, std::memory_order_relaxed);
	m_summedFilterSpectrumSnapshotSequence.fetch_add(1, std::memory_order_release);

	if (hasFilterSpectrum)
	{
		for (int channel = 0; channel < channels; ++channel)
		{
			auto* channelBuffer = buffer.getWritePointer(channel);
			auto& spectrumApply = m_spectrumApply[static_cast<size_t>(channel)];
			spectrumApply.set(m_summedFilterSpectrum);
			spectrumApply.processBlock(channelBuffer, samples, false);
		}
	}
}

bool SpectrumMatchFFTAudioProcessor::copySummedFilterSpectrum(std::vector<float>& destination) const
{
	const auto sequence = m_summedFilterSpectrumSnapshotSequence.load(std::memory_order_acquire);
	if ((sequence & 1u) != 0)
		return false;

	const auto size = m_summedFilterSpectrumSnapshotSize.load(std::memory_order_relaxed);
	destination.resize(size);
	for (size_t bin = 0; bin < size; ++bin)
		destination[bin] = m_summedFilterSpectrumSnapshot[bin].load(std::memory_order_relaxed);

	return sequence == m_summedFilterSpectrumSnapshotSequence.load(std::memory_order_acquire);
}

	//==============================================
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
	for (auto& spectrumProcessor : m_spectrumMatchFFT)
		spectrumProcessor->saveSpectrumsToState();
	auto state = apvts.copyState();
	std::unique_ptr<juce::XmlElement> xml(state.createXml());
	copyXmlToBinary(*xml, destData);
}

void SpectrumMatchFFTAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
	std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));

	if (xmlState.get() != nullptr && xmlState->hasTagName(apvts.state.getType()))
	{
		apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
		for (auto& spectrumProcessor : m_spectrumMatchFFT)
		{
			spectrumProcessor->setState(apvts.state);
			spectrumProcessor->loadSpectrumsFromState();
		}
	}
}

juce::AudioProcessorValueTreeState::ParameterLayout SpectrumMatchFFTAudioProcessor::createParameterLayout(size_t instanceCount)
{
	APVTS::ParameterLayout layout;

	using namespace juce;

	for (size_t instanceIndex = 0; instanceIndex < instanceCount; ++instanceIndex)
	{
		layout.add(std::make_unique<juce::AudioParameterFloat>(getParameterID(Parameters::HighPassFilter, instanceIndex), getParameterID(Parameters::HighPassFilter, instanceIndex), NormalisableRange<float>(20.0f, 660.0f, 1.0f, 0.45f), 20.0f));
		layout.add(std::make_unique<juce::AudioParameterFloat>(getParameterID(Parameters::LowPassFilter, instanceIndex), getParameterID(Parameters::LowPassFilter, instanceIndex), NormalisableRange<float>(660.0f, 20000.0f, 1.0f, 0.45f), 20000.0f));
		layout.add(std::make_unique<juce::AudioParameterFloat>(getParameterID(Parameters::FrequencyShift, instanceIndex), getParameterID(Parameters::FrequencyShift, instanceIndex), NormalisableRange<float>(0.25f, 4.0f, 0.01f, 0.45f), 1.0f));
		layout.add(std::make_unique<juce::AudioParameterFloat>(getParameterID(Parameters::Resolution, instanceIndex), getParameterID(Parameters::Resolution, instanceIndex), NormalisableRange<float>(1.0f, 12.0f, 1.0f, 1.0f), 1.0f));
		layout.add(std::make_unique<juce::AudioParameterFloat>(getParameterID(Parameters::Blend, instanceIndex), getParameterID(Parameters::Blend, instanceIndex), NormalisableRange<float>(-100.0f, 200.0f, 1.0f, 1.0f), 0.0f));
		layout.add(std::make_unique<juce::AudioParameterFloat>(getParameterID(Parameters::Ammount, instanceIndex), getParameterID(Parameters::Ammount, instanceIndex), NormalisableRange<float>(-200.0f, 200.0f, 1.0f, 1.0f), 100.0f));
		layout.add(std::make_unique<juce::AudioParameterFloat>(getParameterID(Parameters::Volume, instanceIndex), getParameterID(Parameters::Volume, instanceIndex), NormalisableRange<float>(-18.0f, 18.0f, 0.1f, 1.0f), 0.0f));

		static constexpr const char* showNames[] = { "A", "B", "C", "T" };
		for (size_t slotIndex = 0; slotIndex < zazzDSP::SpectrumMatchFFT::slotCount; ++slotIndex)
		{
			const auto slot = static_cast<SpectrumSlot>(slotIndex);
			layout.add(std::make_unique<juce::AudioParameterBool>(getLearnParameterID(slot, instanceIndex), getLearnParameterID(slot, instanceIndex), false));
			layout.add(std::make_unique<juce::AudioParameterBool>(getShowParameterID(slot, instanceIndex), showNames[slotIndex], true));
		}

		static constexpr const char* actionNames[] = {
			"Load Source A", "Load Source B", "Load Source C", "Load Target",
			"Save Source A", "Save Source B", "Save Source C", "Save Target",
			"Clear Source A", "Clear Source B", "Clear Source C", "Clear Target"
		};
		for (const auto* actionName : actionNames)
		{
			const auto parameterID = getActionParameterID(actionName, instanceIndex);
			layout.add(std::make_unique<juce::AudioParameterBool>(parameterID, parameterID, false));
		}
	}

	return layout;
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SpectrumMatchFFTAudioProcessor();
}
