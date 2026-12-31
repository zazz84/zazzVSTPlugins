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

#include <cmath>
#include <limits>

//==============================================================================

const juce::Identifier SpectrumMatchFFTAudioProcessor::manualSpectrumStateID("ManualSpectrum");
const juce::Identifier SpectrumMatchFFTAudioProcessor::sharedEQCurveStateID("SharedEQCurve");

namespace
{
	int fftSizeForChoice(int choice)
	{
		static constexpr int fftSizes[] = { 512, 1024, 2048, 4096, 8192, 16384 };
		return fftSizes[juce::jlimit(0, 5, choice)];
	}
}

bool SharedEQCurveResource::setPoints(const std::vector<SharedEQCurvePoint>& points,
	const ManualSpectrumFilterSettings& filterSettings, double sampleRate)
{
	const juce::ScopedLock lock(m_pointsLock);
	bool unchanged = m_points.size() == points.size()
		&& m_sampleRate == sampleRate
		&& m_filterSettings.highPassFrequencyHz == filterSettings.highPassFrequencyHz
		&& m_filterSettings.highPassSlopeDbPerOctave == filterSettings.highPassSlopeDbPerOctave
		&& m_filterSettings.lowPassFrequencyHz == filterSettings.lowPassFrequencyHz
		&& m_filterSettings.lowPassSlopeDbPerOctave == filterSettings.lowPassSlopeDbPerOctave;
	for (size_t index = 0; unchanged && index < points.size(); ++index)
		unchanged = m_points[index].frequencyHz == points[index].frequencyHz
			&& m_points[index].gainDb == points[index].gainDb
			&& m_points[index].controlsFftBins == points[index].controlsFftBins
			&& m_points[index].widthBins == points[index].widthBins;
	if (unchanged)
		return false;

	m_sequence.fetch_add(1, std::memory_order_acq_rel);
	m_points = points;
	m_filterSettings = filterSettings;
	m_highPassFrequencyHz.store(filterSettings.highPassFrequencyHz, std::memory_order_relaxed);
	m_highPassSlopeDbPerOctave.store(filterSettings.highPassSlopeDbPerOctave, std::memory_order_relaxed);
	m_lowPassFrequencyHz.store(filterSettings.lowPassFrequencyHz, std::memory_order_relaxed);
	m_lowPassSlopeDbPerOctave.store(filterSettings.lowPassSlopeDbPerOctave, std::memory_order_relaxed);
	m_sampleRate = sampleRate;
	m_active.store(!points.empty() || filterSettings.highPassSlopeDbPerOctave > 0
		|| filterSettings.lowPassSlopeDbPerOctave > 0, std::memory_order_relaxed);
	constexpr float minimumFrequency = 20.0f;
	constexpr float maximumFrequency = 20000.0f;
	const float logFrequencyRange = std::log(maximumFrequency / minimumFrequency);
	std::vector<const SharedEQCurvePoint*> interpolatedPoints;
	interpolatedPoints.reserve(points.size());
	for (const auto& point : points)
	{
		if (!point.controlsFftBins)
			interpolatedPoints.push_back(&point);
	}
	for (size_t fftSizeIndex = 0; fftSizeIndex < fftSizeCount; ++fftSizeIndex)
	{
		const int fftSize = 512 << fftSizeIndex;
		const int numBins = fftSize / 2 + 1;
		const float binFrequency = static_cast<float>(sampleRate / fftSize);
		for (size_t bin = 0; bin < fftBinCount; ++bin)
			m_binSpecificGainDb[fftSizeIndex][bin].store(-1000.0f, std::memory_order_relaxed);
		for (const auto& point : points)
		{
			if (!point.controlsFftBins)
				continue;
			const int widthBins = std::min(point.widthBins, numBins);
			const int centerBin = static_cast<int>(std::round(point.frequencyHz / binFrequency));
			int firstBin = juce::jmax(0, centerBin - (widthBins - 1) / 2);
			if (firstBin + widthBins > numBins)
				firstBin = numBins - widthBins;
			for (int bin = firstBin; bin < firstBin + widthBins; ++bin)
				m_binSpecificGainDb[fftSizeIndex][static_cast<size_t>(bin)].store(point.gainDb, std::memory_order_relaxed);
		}
	}
	for (size_t sample = 0; sample < curveSampleCount; ++sample)
	{
		const float fraction = static_cast<float>(sample) / static_cast<float>(curveSampleCount - 1);
		const float frequency = sample + 1 == curveSampleCount
			? maximumFrequency : minimumFrequency * std::exp(fraction * logFrequencyRange);
		float gainDb = 0.0f;
		if (!interpolatedPoints.empty())
		{
			const auto upper = std::lower_bound(interpolatedPoints.begin(), interpolatedPoints.end(), frequency,
				[](const SharedEQCurvePoint* point, float value) { return point->frequencyHz < value; });
			if (upper != interpolatedPoints.end() && (*upper)->frequencyHz == frequency)
				gainDb = (*upper)->gainDb;
			else if (upper == interpolatedPoints.end() && interpolatedPoints.back()->frequencyHz == frequency)
				gainDb = interpolatedPoints.back()->gainDb;
			else if (upper != interpolatedPoints.begin() && upper != interpolatedPoints.end())
			{
				const auto& lowerPoint = **std::prev(upper);
				const auto& upperPoint = **upper;
				const float pointFraction = (std::log(frequency) - std::log(lowerPoint.frequencyHz))
					/ (std::log(upperPoint.frequencyHz) - std::log(lowerPoint.frequencyHz));
				gainDb = juce::jmap(pointFraction, lowerPoint.gainDb, upperPoint.gainDb);
			}
		}
		m_curveDb[sample].store(gainDb, std::memory_order_relaxed);
	}
	m_sequence.fetch_add(1, std::memory_order_release);
	m_revision.fetch_add(1, std::memory_order_release);
	return true;
}

bool SharedEQCurveResource::copyPoints(std::vector<SharedEQCurvePoint>& points,
	ManualSpectrumFilterSettings& filterSettings) const
{
	const juce::ScopedLock lock(m_pointsLock);
	points = m_points;
	filterSettings = m_filterSettings;
	return true;
}

bool SharedEQCurveResource::copyCurve(std::array<float, curveSampleCount>& curveDb,
	std::array<float, fftBinCount>& binSpecificGainDb, int fftSize, bool& active,
	ManualSpectrumFilterSettings& filterSettings) const
{
	const auto sequence = m_sequence.load(std::memory_order_acquire);
	if ((sequence & 1u) != 0)
		return false;

	active = m_active.load(std::memory_order_relaxed);
	filterSettings.highPassFrequencyHz = m_highPassFrequencyHz.load(std::memory_order_relaxed);
	filterSettings.highPassSlopeDbPerOctave = m_highPassSlopeDbPerOctave.load(std::memory_order_relaxed);
	filterSettings.lowPassFrequencyHz = m_lowPassFrequencyHz.load(std::memory_order_relaxed);
	filterSettings.lowPassSlopeDbPerOctave = m_lowPassSlopeDbPerOctave.load(std::memory_order_relaxed);
	for (size_t sample = 0; sample < curveSampleCount; ++sample)
		curveDb[sample] = m_curveDb[sample].load(std::memory_order_relaxed);
	binSpecificGainDb.fill(std::numeric_limits<float>::quiet_NaN());
	const auto fftSizeIndex = static_cast<size_t>(std::log2(static_cast<float>(fftSize / 512)));
	if (fftSizeIndex >= fftSizeCount || (512 << fftSizeIndex) != fftSize)
		return false;
	const int numBins = fftSize / 2 + 1;
	for (int bin = 0; bin < numBins; ++bin)
		binSpecificGainDb[static_cast<size_t>(bin)] =
			m_binSpecificGainDb[fftSizeIndex][static_cast<size_t>(bin)].load(std::memory_order_relaxed);
	return sequence == m_sequence.load(std::memory_order_acquire);
}

const std::string SpectrumMatchFFTAudioProcessor::paramsNames[] = { "LP", "HP", "Shift", "Resolution", "Blend", "Ammount", "Volume" };
const std::string SpectrumMatchFFTAudioProcessor::labelNames[] = { "LP", "HP", "Shift", "Resolution", "Blend", "Amount", "Volume" };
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
	m_fftSizeParameter = apvts.getRawParameterValue(getFFTSizeParameterID());
	const int initialFFTSize = zazzDSP::SpectrumMatchFFT::defaultFFTSize;
	m_spectrumMatchFFT.reserve(m_numMatchInstances);
	for (size_t instanceIndex = 0; instanceIndex < m_numMatchInstances; ++instanceIndex)
		m_spectrumMatchFFT.push_back(std::make_unique<zazzDSP::SpectrumMatchFFT>(
			initialFFTSize, apvts.state, instanceIndex));
	for (auto& spectrumApply : m_spectrumApply)
		spectrumApply = std::make_unique<SpectrumMatchFFTApply>(initialFFTSize);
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
	const auto initialBinCount = static_cast<size_t>(initialFFTSize / 2 + 1);
	m_summedFilterSpectrum.resize(initialBinCount, 1.0f);
	m_manualSpectrumRuntime.resize(initialBinCount, 1.0f);
	m_sharedEQRuntime.resize(initialBinCount, 1.0f);
	apvts.addParameterListener(getFFTSizeParameterID(), this);
}

SpectrumMatchFFTAudioProcessor::~SpectrumMatchFFTAudioProcessor()
{
	apvts.removeParameterListener(getFFTSizeParameterID(), this);
	cancelPendingUpdate();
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
		spectrumApply->init(sr);
	m_sharedEQRuntimeNeedsUpdate = true;

	std::vector<ManualSpectrumPoint> manualPoints;
	ManualSpectrumFilterSettings manualFilterSettings;
	if (copyManualSpectrumPoints(manualPoints, manualFilterSettings))
		setManualSpectrumPoints(manualPoints, manualFilterSettings, true);
	std::vector<SharedEQCurvePoint> sharedEQPoints;
	ManualSpectrumFilterSettings sharedFilterSettings;
	if (copySharedEQCurvePointsFromState(sharedEQPoints, sharedFilterSettings))
		setSharedEQCurvePoints(sharedEQPoints, sharedFilterSettings);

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
		spectrumApply->reset();
}

void SpectrumMatchFFTAudioProcessor::parameterChanged(const juce::String& parameterID, float newValue)
{
	juce::ignoreUnused(newValue);
	if (parameterID == getFFTSizeParameterID())
		triggerAsyncUpdate();
}

void SpectrumMatchFFTAudioProcessor::handleAsyncUpdate()
{
	if (m_fftSizeParameter != nullptr)
		applyFFTSize(fftSizeForChoice(static_cast<int>(std::lround(m_fftSizeParameter->load()))));
}

void SpectrumMatchFFTAudioProcessor::applyFFTSize(int fftSize, bool preserveStoredSpectrums)
{
	if (fftSize == m_currentFFTSize)
		return;
	if (!juce::isPowerOfTwo(fftSize) || fftSize < 512
		|| fftSize > zazzDSP::SpectrumMatchFFT::maximumFFTSize)
		return;

	suspendProcessing(true);
	for (auto& spectrumProcessor : m_spectrumMatchFFT)
		spectrumProcessor->setFFTSize(fftSize, preserveStoredSpectrums);
	m_currentFFTSize = fftSize;
	const auto binCount = static_cast<size_t>(fftSize / 2 + 1);
	const int sampleRate = static_cast<int>(getSampleRate());
	for (auto& spectrumApply : m_spectrumApply)
	{
		spectrumApply = std::make_unique<SpectrumMatchFFTApply>(fftSize);
		spectrumApply->init(sampleRate);
	}
	m_summedFilterSpectrum.assign(binCount, 1.0f);
	m_manualSpectrumRuntime.assign(binCount, 1.0f);
	m_sharedEQRuntime.assign(binCount, 1.0f);
	m_manualSpectrumSnapshotSize.store(0, std::memory_order_release);
	m_summedFilterSpectrumSnapshotSize.store(0, std::memory_order_release);
	m_hasManualSpectrum = false;
	m_hasSharedEQ = false;
	m_sharedEQRuntimeNeedsUpdate = true;
	m_lastSharedEQCurveRevision = 0;
	setLatencySamples(fftSize);

	std::vector<ManualSpectrumPoint> manualPoints;
	ManualSpectrumFilterSettings manualFilterSettings;
	if (copyManualSpectrumPoints(manualPoints, manualFilterSettings))
		setManualSpectrumPoints(manualPoints, manualFilterSettings, true);
	std::vector<SharedEQCurvePoint> sharedEQPoints;
	ManualSpectrumFilterSettings sharedFilterSettings;
	if (copySharedEQCurvePointsFromState(sharedEQPoints, sharedFilterSettings))
		setSharedEQCurvePoints(sharedEQPoints, sharedFilterSettings);
	suspendProcessing(false);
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

	const auto manualSpectrumSequence = m_manualSpectrumSnapshotSequence.load(std::memory_order_acquire);
	if ((manualSpectrumSequence & 1u) == 0 && manualSpectrumSequence != m_lastManualSpectrumSnapshotSequence)
	{
		const auto manualSpectrumSize = m_manualSpectrumSnapshotSize.load(std::memory_order_relaxed);
		if (manualSpectrumSequence == m_manualSpectrumSnapshotSequence.load(std::memory_order_acquire))
		{
			if (manualSpectrumSize != 0 && manualSpectrumSize == m_manualSpectrumRuntime.size())
				for (size_t bin = 0; bin < manualSpectrumSize; ++bin)
					m_manualSpectrumRuntime[bin] = m_manualSpectrumSnapshot[bin].load(std::memory_order_relaxed);
			m_hasManualSpectrum = manualSpectrumSize != 0 && manualSpectrumSize == m_manualSpectrumRuntime.size();
			m_lastManualSpectrumSnapshotSequence = manualSpectrumSequence;
		}
	}

	const auto sharedEQRevision = m_sharedEQCurve->getRevision();
	if (m_sharedEQRuntimeNeedsUpdate || sharedEQRevision != m_lastSharedEQCurveRevision)
	{
		std::array<float, SharedEQCurveResource::curveSampleCount> sharedCurveDb{};
		std::array<float, SharedEQCurveResource::fftBinCount> sharedBinSpecificGainDb{};
		bool sharedCurveActive = false;
		ManualSpectrumFilterSettings sharedFilterSettings;
		if (m_sharedEQCurve->copyCurve(sharedCurveDb, sharedBinSpecificGainDb, getFFTSize(),
			sharedCurveActive, sharedFilterSettings)
			&& sharedEQRevision == m_sharedEQCurve->getRevision())
		{
			std::fill(m_sharedEQRuntime.begin(), m_sharedEQRuntime.end(), 1.0f);
			if (sharedCurveActive)
			{
				constexpr float minimumFrequency = 20.0f;
				constexpr float maximumFrequency = 20000.0f;
				const float logFrequencyRange = std::log(maximumFrequency / minimumFrequency);
				const double sampleRate = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
				for (size_t bin = 0; bin < m_sharedEQRuntime.size(); ++bin)
				{
					const float frequency = static_cast<float>(bin * sampleRate / getFFTSize());
					float gainDb = 0.0f;
					if (frequency > minimumFrequency && frequency < maximumFrequency)
					{
						const float samplePosition = std::log(frequency / minimumFrequency) / logFrequencyRange
							* static_cast<float>(SharedEQCurveResource::curveSampleCount - 1);
						const auto lowerSample = static_cast<size_t>(samplePosition);
						const auto upperSample = std::min(lowerSample + 1, SharedEQCurveResource::curveSampleCount - 1);
						const float fraction = samplePosition - static_cast<float>(lowerSample);
						gainDb = juce::jmap(fraction, sharedCurveDb[lowerSample], sharedCurveDb[upperSample]);
					}
					if (std::isfinite(sharedBinSpecificGainDb[bin]) && sharedBinSpecificGainDb[bin] > -1000.0f)
						gainDb = sharedBinSpecificGainDb[bin];
					if (sharedFilterSettings.highPassSlopeDbPerOctave > 0)
					{
						if (frequency <= 0.0f)
							gainDb = -1000.0f;
						else
					{
						const double ratio = static_cast<double>(sharedFilterSettings.highPassFrequencyHz) / frequency;
						const double order = sharedFilterSettings.highPassSlopeDbPerOctave / 6.0;
						gainDb -= static_cast<float>(10.0 * std::log10(1.0 + std::pow(ratio, 2.0 * order)));
					}
					}
					if (sharedFilterSettings.lowPassSlopeDbPerOctave > 0)
					{
						const double ratio = static_cast<double>(frequency) / sharedFilterSettings.lowPassFrequencyHz;
						const double order = sharedFilterSettings.lowPassSlopeDbPerOctave / 6.0;
						gainDb -= static_cast<float>(10.0 * std::log10(1.0 + std::pow(ratio, 2.0 * order)));
					}
					m_sharedEQRuntime[bin] = juce::Decibels::decibelsToGain(gainDb);
				}
			}
			m_hasSharedEQ = sharedCurveActive;
			m_lastSharedEQCurveRevision = sharedEQRevision;
			m_sharedEQRuntimeNeedsUpdate = false;
		}
	}

	std::fill(m_summedFilterSpectrum.begin(), m_summedFilterSpectrum.end(), 1.0f);
	bool hasFilterSpectrum = false;
	for (const auto& spectrumProcessor : m_spectrumMatchFFT)
	{
		const auto& filterSpectrum = spectrumProcessor->getFilterSpectrumRuntime();
		if (filterSpectrum.empty())
			continue;

		hasFilterSpectrum = true;
		const auto binCount = std::min(filterSpectrum.size(), m_summedFilterSpectrum.size());
		for (size_t bin = 0; bin < binCount; ++bin)
			m_summedFilterSpectrum[bin] *= filterSpectrum[bin];
	}

	if (m_hasManualSpectrum)
	{
		hasFilterSpectrum = true;
		for (size_t bin = 0; bin < m_manualSpectrumRuntime.size(); ++bin)
			m_summedFilterSpectrum[bin] *= m_manualSpectrumRuntime[bin];
	}
	if (m_hasSharedEQ)
	{
		hasFilterSpectrum = true;
		for (size_t bin = 0; bin < m_sharedEQRuntime.size(); ++bin)
			m_summedFilterSpectrum[bin] *= m_sharedEQRuntime[bin];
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
			auto& spectrumApply = *m_spectrumApply[static_cast<size_t>(channel)];
			spectrumApply.set(m_summedFilterSpectrum);
			spectrumApply.processBlock(channelBuffer, samples, false);
		}
	}
}

bool SpectrumMatchFFTAudioProcessor::setManualSpectrumPoints(const std::vector<ManualSpectrumPoint>& points,
	const ManualSpectrumFilterSettings& filterSettings, bool forceUpdate)
{
	constexpr float minimumFrequency = 20.0f;
	constexpr float maximumFrequency = 20000.0f;
	constexpr float minimumGainDb = -24.0f;
	constexpr float maximumGainDb = 24.0f;
	const auto validSlope = [](int slope)
		{ return slope == 0 || slope == 6 || slope == 12 || slope == 24 || slope == 48; };
	if (!std::isfinite(filterSettings.highPassFrequencyHz) || !std::isfinite(filterSettings.lowPassFrequencyHz)
		|| filterSettings.highPassFrequencyHz < minimumFrequency || filterSettings.highPassFrequencyHz > maximumFrequency
		|| filterSettings.lowPassFrequencyHz < minimumFrequency || filterSettings.lowPassFrequencyHz > maximumFrequency
		|| filterSettings.highPassFrequencyHz > filterSettings.lowPassFrequencyHz
		|| !validSlope(filterSettings.highPassSlopeDbPerOctave) || !validSlope(filterSettings.lowPassSlopeDbPerOctave))
		return false;

	const double sampleRate = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
	const float binFrequency = static_cast<float>(sampleRate / getFFTSize());
	const int totalBinCount = getNumBins();
	float previousFrequency = 0.0f;
	for (const auto& point : points)
	{
		if (!std::isfinite(point.frequencyHz) || !std::isfinite(point.gainDb)
			|| point.frequencyHz < minimumFrequency || point.frequencyHz > maximumFrequency
			|| point.gainDb < minimumGainDb || point.gainDb > maximumGainDb
			|| point.frequencyHz <= previousFrequency || point.widthBins < 1
			|| point.widthBins > static_cast<int>(spectrumBinCount))
			return false;
		if (point.controlsFftBins && (point.frequencyHz == minimumFrequency || point.frequencyHz == maximumFrequency))
			return false;
		previousFrequency = point.frequencyHz;
	}

	auto stateNode = apvts.state.getChildWithName(manualSpectrumStateID);
	bool unchanged = stateNode.isValid() && stateNode.getNumChildren() == static_cast<int>(points.size())
		&& static_cast<float>(stateNode.getProperty("highPassFrequencyHz", minimumFrequency)) == filterSettings.highPassFrequencyHz
		&& static_cast<int>(stateNode.getProperty("highPassSlopeDbPerOctave", 0)) == filterSettings.highPassSlopeDbPerOctave
		&& static_cast<float>(stateNode.getProperty("lowPassFrequencyHz", maximumFrequency)) == filterSettings.lowPassFrequencyHz
		&& static_cast<int>(stateNode.getProperty("lowPassSlopeDbPerOctave", 0)) == filterSettings.lowPassSlopeDbPerOctave;
	if (unchanged)
	{
		for (int index = 0; index < stateNode.getNumChildren(); ++index)
		{
			const auto pointIndex = static_cast<size_t>(index);
			const auto pointNode = stateNode.getChild(index);
			if (static_cast<float>(pointNode.getProperty("frequencyHz")) != points[pointIndex].frequencyHz
				|| static_cast<float>(pointNode.getProperty("gainDb")) != points[pointIndex].gainDb
				|| static_cast<bool>(pointNode.getProperty("controlsFftBins", false)) != points[pointIndex].controlsFftBins
				|| static_cast<int>(pointNode.getProperty("widthBins", 1)) != points[pointIndex].widthBins)
			{
				unchanged = false;
				break;
			}
		}
	}
	if (!unchanged)
	{
		juce::ValueTree newStateNode(manualSpectrumStateID);
		newStateNode.setProperty("highPassFrequencyHz", filterSettings.highPassFrequencyHz, nullptr);
		newStateNode.setProperty("highPassSlopeDbPerOctave", filterSettings.highPassSlopeDbPerOctave, nullptr);
		newStateNode.setProperty("lowPassFrequencyHz", filterSettings.lowPassFrequencyHz, nullptr);
		newStateNode.setProperty("lowPassSlopeDbPerOctave", filterSettings.lowPassSlopeDbPerOctave, nullptr);
		for (const auto& point : points)
		{
			juce::ValueTree pointNode("Point");
			pointNode.setProperty("frequencyHz", point.frequencyHz, nullptr);
			pointNode.setProperty("gainDb", point.gainDb, nullptr);
			pointNode.setProperty("controlsFftBins", point.controlsFftBins, nullptr);
			pointNode.setProperty("widthBins", point.widthBins, nullptr);
			newStateNode.addChild(pointNode, -1, nullptr);
		}

		const int existingIndex = apvts.state.indexOf(stateNode);
		if (stateNode.isValid())
			apvts.state.removeChild(stateNode, nullptr);
		apvts.state.addChild(newStateNode, existingIndex, nullptr);
	}
	else if (!forceUpdate)
	{
		return true;
	}

	std::vector<const ManualSpectrumPoint*> curvePoints;
	curvePoints.reserve(points.size());
	for (const auto& point : points)
		if (!point.controlsFftBins)
			curvePoints.push_back(&point);
	std::vector<float> binSpecificGainDb(static_cast<size_t>(totalBinCount), std::numeric_limits<float>::quiet_NaN());
	for (const auto& point : points)
	{
		if (!point.controlsFftBins)
			continue;
		const int widthBins = std::min(point.widthBins, totalBinCount);
		const int centerBin = static_cast<int>(std::round(point.frequencyHz / binFrequency));
		int firstBin = juce::jmax(0, centerBin - (widthBins - 1) / 2);
		if (firstBin + widthBins > totalBinCount)
			firstBin = totalBinCount - widthBins;
		for (int bin = firstBin; bin < firstBin + widthBins; ++bin)
			binSpecificGainDb[static_cast<size_t>(bin)] = point.gainDb;
	}

	std::vector<float> spectrum(static_cast<size_t>(totalBinCount), 1.0f);
	for (size_t bin = 0; bin < spectrum.size(); ++bin)
	{
		const float frequency = static_cast<float>(bin) * binFrequency;
		float gainDb = 0.0f;
		if (!curvePoints.empty() && frequency > minimumFrequency && frequency < maximumFrequency)
		{
			const auto upper = std::lower_bound(curvePoints.begin(), curvePoints.end(), frequency,
				[](const ManualSpectrumPoint* point, float value) { return point->frequencyHz < value; });
			const float lowerFrequency = upper == curvePoints.begin() ? minimumFrequency : (*std::prev(upper))->frequencyHz;
			const float lowerGainDb = upper == curvePoints.begin() ? 0.0f : (*std::prev(upper))->gainDb;
			const float upperFrequency = upper == curvePoints.end() ? maximumFrequency : (*upper)->frequencyHz;
			const float upperGainDb = upper == curvePoints.end() ? 0.0f : (*upper)->gainDb;
			if (upperFrequency > lowerFrequency)
			{
				const float fraction = (std::log(frequency) - std::log(lowerFrequency))
					/ (std::log(upperFrequency) - std::log(lowerFrequency));
				gainDb = juce::jmap(fraction, lowerGainDb, upperGainDb);
			}
			else
				gainDb = upperGainDb;
		}
		if (std::isfinite(binSpecificGainDb[bin]))
			gainDb = binSpecificGainDb[bin];
		if (filterSettings.highPassSlopeDbPerOctave > 0)
		{
			if (frequency <= 0.0f)
				gainDb = -1000.0f;
			else
			{
				const double ratio = static_cast<double>(filterSettings.highPassFrequencyHz) / frequency;
				const double order = filterSettings.highPassSlopeDbPerOctave / 6.0;
				gainDb -= static_cast<float>(10.0 * std::log10(1.0 + std::pow(ratio, 2.0 * order)));
			}
		}
		if (filterSettings.lowPassSlopeDbPerOctave > 0)
		{
			const double ratio = static_cast<double>(frequency) / filterSettings.lowPassFrequencyHz;
			const double order = filterSettings.lowPassSlopeDbPerOctave / 6.0;
			gainDb -= static_cast<float>(10.0 * std::log10(1.0 + std::pow(ratio, 2.0 * order)));
		}
		spectrum[bin] = juce::Decibels::decibelsToGain(gainDb);
	}

	m_manualSpectrumSnapshotSequence.fetch_add(1, std::memory_order_acq_rel);
	for (size_t bin = 0; bin < spectrum.size(); ++bin)
		m_manualSpectrumSnapshot[bin].store(spectrum[bin], std::memory_order_relaxed);
	const bool hasManualCurveOrFilter = !points.empty()
		|| filterSettings.highPassSlopeDbPerOctave > 0 || filterSettings.lowPassSlopeDbPerOctave > 0;
	m_manualSpectrumSnapshotSize.store(hasManualCurveOrFilter ? spectrum.size() : 0, std::memory_order_relaxed);
	m_manualSpectrumSnapshotSequence.fetch_add(1, std::memory_order_release);
	m_manualSpectrumRevision.fetch_add(1, std::memory_order_release);
	return true;
}

bool SpectrumMatchFFTAudioProcessor::copyManualSpectrumPoints(std::vector<ManualSpectrumPoint>& points,
	ManualSpectrumFilterSettings& filterSettings) const
{
	points.clear();
	filterSettings = {};
	const auto stateNode = apvts.state.getChildWithName(manualSpectrumStateID);
	if (!stateNode.isValid())
		return true;

	filterSettings.highPassFrequencyHz = static_cast<float>(stateNode.getProperty("highPassFrequencyHz", 20.0f));
	filterSettings.highPassSlopeDbPerOctave = static_cast<int>(stateNode.getProperty("highPassSlopeDbPerOctave", 0));
	filterSettings.lowPassFrequencyHz = static_cast<float>(stateNode.getProperty("lowPassFrequencyHz", 20000.0f));
	filterSettings.lowPassSlopeDbPerOctave = static_cast<int>(stateNode.getProperty("lowPassSlopeDbPerOctave", 0));
	const auto validSlope = [](int slope)
		{ return slope == 0 || slope == 6 || slope == 12 || slope == 24 || slope == 48; };
	if (!std::isfinite(filterSettings.highPassFrequencyHz) || filterSettings.highPassFrequencyHz < 20.0f
		|| filterSettings.highPassFrequencyHz > 20000.0f || !validSlope(filterSettings.highPassSlopeDbPerOctave))
	{
		filterSettings.highPassFrequencyHz = 20.0f;
		filterSettings.highPassSlopeDbPerOctave = 0;
	}
	if (!std::isfinite(filterSettings.lowPassFrequencyHz) || filterSettings.lowPassFrequencyHz < 20.0f
		|| filterSettings.lowPassFrequencyHz > 20000.0f || !validSlope(filterSettings.lowPassSlopeDbPerOctave))
	{
		filterSettings.lowPassFrequencyHz = 20000.0f;
		filterSettings.lowPassSlopeDbPerOctave = 0;
	}
	if (filterSettings.highPassFrequencyHz > filterSettings.lowPassFrequencyHz)
		filterSettings.highPassFrequencyHz = filterSettings.lowPassFrequencyHz;

	constexpr float minimumFrequency = 20.0f;
	constexpr float maximumFrequency = 20000.0f;
	constexpr float minimumGainDb = -24.0f;
	constexpr float maximumGainDb = 24.0f;
	points.reserve(static_cast<size_t>(stateNode.getNumChildren()));
	for (int index = 0; index < stateNode.getNumChildren(); ++index)
	{
		const auto pointNode = stateNode.getChild(index);
		ManualSpectrumPoint point{
			static_cast<float>(pointNode.getProperty("frequencyHz")),
			static_cast<float>(pointNode.getProperty("gainDb")),
			static_cast<bool>(pointNode.getProperty("controlsFftBins", false)),
			static_cast<int>(pointNode.getProperty("widthBins", 1))
		};
		if (!std::isfinite(point.frequencyHz) || !std::isfinite(point.gainDb)
			|| point.frequencyHz < minimumFrequency || point.frequencyHz > maximumFrequency
			|| point.gainDb < minimumGainDb || point.gainDb > maximumGainDb
			|| point.widthBins < 1 || point.widthBins > static_cast<int>(spectrumBinCount))
			continue;
		points.push_back(point);
	}
	std::stable_sort(points.begin(), points.end(), [](const ManualSpectrumPoint& first, const ManualSpectrumPoint& second)
		{ return first.frequencyHz < second.frequencyHz; });
	points.erase(std::unique(points.begin(), points.end(), [](const ManualSpectrumPoint& first, const ManualSpectrumPoint& second)
		{ return first.frequencyHz == second.frequencyHz; }), points.end());
	return true;
}

bool SpectrumMatchFFTAudioProcessor::copySharedEQCurvePoints(std::vector<SharedEQCurvePoint>& points,
	ManualSpectrumFilterSettings& filterSettings) const
{
	return m_sharedEQCurve->copyPoints(points, filterSettings);
}

unsigned int SpectrumMatchFFTAudioProcessor::getSharedEQCurveRevision() const noexcept
{
	return m_sharedEQCurve->getRevision();
}

bool SpectrumMatchFFTAudioProcessor::copySharedEQCurvePointsFromState(std::vector<SharedEQCurvePoint>& points,
	ManualSpectrumFilterSettings& filterSettings) const
{
	points.clear();
	filterSettings = {};
	const auto stateNode = apvts.state.getChildWithName(sharedEQCurveStateID);
	if (!stateNode.isValid())
		return false;

	filterSettings.highPassFrequencyHz = static_cast<float>(stateNode.getProperty("highPassFrequencyHz", 20.0f));
	filterSettings.highPassSlopeDbPerOctave = static_cast<int>(stateNode.getProperty("highPassSlopeDbPerOctave", 0));
	filterSettings.lowPassFrequencyHz = static_cast<float>(stateNode.getProperty("lowPassFrequencyHz", 20000.0f));
	filterSettings.lowPassSlopeDbPerOctave = static_cast<int>(stateNode.getProperty("lowPassSlopeDbPerOctave", 0));
	const auto validSlope = [](int slope)
		{ return slope == 0 || slope == 6 || slope == 12 || slope == 24 || slope == 48; };
	if (!std::isfinite(filterSettings.highPassFrequencyHz) || filterSettings.highPassFrequencyHz < 20.0f
		|| filterSettings.highPassFrequencyHz > 20000.0f || !validSlope(filterSettings.highPassSlopeDbPerOctave))
	{
		filterSettings.highPassFrequencyHz = 20.0f;
		filterSettings.highPassSlopeDbPerOctave = 0;
	}
	if (!std::isfinite(filterSettings.lowPassFrequencyHz) || filterSettings.lowPassFrequencyHz < 20.0f
		|| filterSettings.lowPassFrequencyHz > 20000.0f || !validSlope(filterSettings.lowPassSlopeDbPerOctave))
	{
		filterSettings.lowPassFrequencyHz = 20000.0f;
		filterSettings.lowPassSlopeDbPerOctave = 0;
	}
	if (filterSettings.highPassFrequencyHz > filterSettings.lowPassFrequencyHz)
		filterSettings.highPassFrequencyHz = filterSettings.lowPassFrequencyHz;

	constexpr float minimumFrequency = 20.0f;
	constexpr float maximumFrequency = 20000.0f;
	constexpr float minimumGainDb = -24.0f;
	constexpr float maximumGainDb = 24.0f;
	points.reserve(static_cast<size_t>(stateNode.getNumChildren()));
	for (int index = 0; index < stateNode.getNumChildren(); ++index)
	{
		const auto pointNode = stateNode.getChild(index);
		SharedEQCurvePoint point{ static_cast<float>(pointNode.getProperty("frequencyHz")),
			static_cast<float>(pointNode.getProperty("gainDb")),
			static_cast<bool>(pointNode.getProperty("controlsFftBins", false)),
			static_cast<int>(pointNode.getProperty("widthBins", 1)) };
		if (std::isfinite(point.frequencyHz) && std::isfinite(point.gainDb)
			&& point.frequencyHz >= minimumFrequency && point.frequencyHz <= maximumFrequency
			&& point.gainDb >= minimumGainDb && point.gainDb <= maximumGainDb
			&& point.widthBins >= 1 && point.widthBins <= static_cast<int>(SharedEQCurveResource::fftBinCount))
			points.push_back(point);
	}
	std::stable_sort(points.begin(), points.end(), [](const SharedEQCurvePoint& first, const SharedEQCurvePoint& second)
		{ return first.frequencyHz < second.frequencyHz; });
	points.erase(std::unique(points.begin(), points.end(), [](const SharedEQCurvePoint& first, const SharedEQCurvePoint& second)
		{ return first.frequencyHz == second.frequencyHz; }), points.end());
	return true;
}

void SpectrumMatchFFTAudioProcessor::storeSharedEQCurvePointsInState(const std::vector<SharedEQCurvePoint>& points,
	const ManualSpectrumFilterSettings& filterSettings)
{
	auto stateNode = apvts.state.getChildWithName(sharedEQCurveStateID);
	bool unchanged = stateNode.isValid() && stateNode.getNumChildren() == static_cast<int>(points.size())
		&& static_cast<float>(stateNode.getProperty("highPassFrequencyHz", 20.0f)) == filterSettings.highPassFrequencyHz
		&& static_cast<int>(stateNode.getProperty("highPassSlopeDbPerOctave", 0)) == filterSettings.highPassSlopeDbPerOctave
		&& static_cast<float>(stateNode.getProperty("lowPassFrequencyHz", 20000.0f)) == filterSettings.lowPassFrequencyHz
		&& static_cast<int>(stateNode.getProperty("lowPassSlopeDbPerOctave", 0)) == filterSettings.lowPassSlopeDbPerOctave;
	if (unchanged)
	{
		for (int index = 0; index < stateNode.getNumChildren(); ++index)
		{
			const auto pointNode = stateNode.getChild(index);
			const auto& point = points[static_cast<size_t>(index)];
			if (static_cast<float>(pointNode.getProperty("frequencyHz")) != point.frequencyHz
				|| static_cast<float>(pointNode.getProperty("gainDb")) != point.gainDb
				|| static_cast<bool>(pointNode.getProperty("controlsFftBins", false)) != point.controlsFftBins
				|| static_cast<int>(pointNode.getProperty("widthBins", 1)) != point.widthBins)
			{
				unchanged = false;
				break;
			}
		}
	}
	if (unchanged)
		return;

	juce::ValueTree newStateNode(sharedEQCurveStateID);
	newStateNode.setProperty("highPassFrequencyHz", filterSettings.highPassFrequencyHz, nullptr);
	newStateNode.setProperty("highPassSlopeDbPerOctave", filterSettings.highPassSlopeDbPerOctave, nullptr);
	newStateNode.setProperty("lowPassFrequencyHz", filterSettings.lowPassFrequencyHz, nullptr);
	newStateNode.setProperty("lowPassSlopeDbPerOctave", filterSettings.lowPassSlopeDbPerOctave, nullptr);
	for (const auto& point : points)
	{
		juce::ValueTree pointNode("Point");
		pointNode.setProperty("frequencyHz", point.frequencyHz, nullptr);
		pointNode.setProperty("gainDb", point.gainDb, nullptr);
		pointNode.setProperty("controlsFftBins", point.controlsFftBins, nullptr);
		pointNode.setProperty("widthBins", point.widthBins, nullptr);
		newStateNode.addChild(pointNode, -1, nullptr);
	}
	const int existingIndex = apvts.state.indexOf(stateNode);
	if (stateNode.isValid())
		apvts.state.removeChild(stateNode, nullptr);
	apvts.state.addChild(newStateNode, existingIndex, nullptr);
}

bool SpectrumMatchFFTAudioProcessor::setSharedEQCurvePoints(const std::vector<SharedEQCurvePoint>& points,
	const ManualSpectrumFilterSettings& filterSettings)
{
	constexpr float minimumFrequency = 20.0f;
	constexpr float maximumFrequency = 20000.0f;
	constexpr float minimumGainDb = -24.0f;
	constexpr float maximumGainDb = 24.0f;
	const auto validSlope = [](int slope)
		{ return slope == 0 || slope == 6 || slope == 12 || slope == 24 || slope == 48; };
	if (!std::isfinite(filterSettings.highPassFrequencyHz) || !std::isfinite(filterSettings.lowPassFrequencyHz)
		|| filterSettings.highPassFrequencyHz < minimumFrequency || filterSettings.highPassFrequencyHz > maximumFrequency
		|| filterSettings.lowPassFrequencyHz < minimumFrequency || filterSettings.lowPassFrequencyHz > maximumFrequency
		|| filterSettings.highPassFrequencyHz > filterSettings.lowPassFrequencyHz
		|| !validSlope(filterSettings.highPassSlopeDbPerOctave) || !validSlope(filterSettings.lowPassSlopeDbPerOctave))
		return false;
	const double sampleRate = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
	const float binFrequency = static_cast<float>(sampleRate / getFFTSize());
	float previousFrequency = 0.0f;
	for (const auto& point : points)
	{
		if (!std::isfinite(point.frequencyHz) || !std::isfinite(point.gainDb)
			|| point.frequencyHz < minimumFrequency || point.frequencyHz > maximumFrequency
			|| point.gainDb < minimumGainDb || point.gainDb > maximumGainDb
			|| point.frequencyHz <= previousFrequency || point.widthBins < 1
			|| point.widthBins > static_cast<int>(SharedEQCurveResource::fftBinCount))
			return false;
		if (point.controlsFftBins && (point.frequencyHz == minimumFrequency || point.frequencyHz == maximumFrequency))
			return false;
		previousFrequency = point.frequencyHz;
	}

	m_sharedEQCurve->setPoints(points, filterSettings, sampleRate);
	storeSharedEQCurvePointsInState(points, filterSettings);
	return true;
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
	std::vector<SharedEQCurvePoint> sharedEQPoints;
	ManualSpectrumFilterSettings sharedFilterSettings;
	copySharedEQCurvePoints(sharedEQPoints, sharedFilterSettings);
	storeSharedEQCurvePointsInState(sharedEQPoints, sharedFilterSettings);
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
			spectrumProcessor->setState(apvts.state);
		applyFFTSize(fftSizeForChoice(static_cast<int>(std::lround(m_fftSizeParameter->load()))), false);
		for (auto& spectrumProcessor : m_spectrumMatchFFT)
			spectrumProcessor->loadSpectrumsFromState();

		std::vector<ManualSpectrumPoint> manualPoints;
		ManualSpectrumFilterSettings manualFilterSettings;
		if (copyManualSpectrumPoints(manualPoints, manualFilterSettings))
			setManualSpectrumPoints(manualPoints, manualFilterSettings, true);
		std::vector<SharedEQCurvePoint> sharedEQPoints;
		ManualSpectrumFilterSettings sharedFilterSettings;
		if (copySharedEQCurvePointsFromState(sharedEQPoints, sharedFilterSettings))
			setSharedEQCurvePoints(sharedEQPoints, sharedFilterSettings);
	}
}

juce::AudioProcessorValueTreeState::ParameterLayout SpectrumMatchFFTAudioProcessor::createParameterLayout(size_t instanceCount)
{
	APVTS::ParameterLayout layout;

	using namespace juce;
	layout.add(std::make_unique<juce::AudioParameterChoice>(getFFTSizeParameterID(), "FFT Size",
		juce::StringArray{ "512", "1024", "2048", "4096", "8192", "16384" }, 3));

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
