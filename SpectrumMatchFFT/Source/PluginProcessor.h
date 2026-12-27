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

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <map>
#include <vector>

#include <JuceHeader.h>

#include "SpectrumMatchFFTDetect.h"
#include "SpectrumMatchFFTApply.h"

//==============================================================================


//==============================================================================
class SpectrumMatchFFTAudioProcessor  : public juce::AudioProcessor
                            #if JucePlugin_Enable_ARA
                             , public juce::AudioProcessorARAExtension
                            #endif
{

public:
    //==============================================================================
    SpectrumMatchFFTAudioProcessor();
    ~SpectrumMatchFFTAudioProcessor() override;

	enum Parameters
    {
        LowPassFilter,
		HighPassFilter,
		FrequencyShift,
		Resolution,
		Blend,
		Ammount,
		Volume,
        COUNT
    };

    static const std::string paramsNames[];
    static const std::string labelNames[];
	static const std::string paramsUnitNames[];
    static const int N_CHANNELS = 2;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

#ifndef JucePlugin_PreferredChannelConfigurations
	bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
#endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //==============================================================================
	struct NoteBin
	{
		int index;   // grouped semitone index
		float energy; // accumulated energy
	};

	// Convert FFT magnitude -> grouped note bins
	std::vector<NoteBin> fftToNoteBins(
		const std::vector<float>& fftMagnitude, // N/2 + 1
		float sampleRate,
		int fftSize,
		int semitoneResolution = 1,              // 1=semitone, 2=whole tone, 12=octave
		float referenceFreq = 440.0f             // A4
	)
	{
		const int numBins = fftMagnitude.size();
		const float binHz = sampleRate / fftSize;

		std::map<int, float> noteEnergy;

		for (int k = 1; k < numBins; ++k) // skip DC
		{
			float freq = k * binHz;
			if (freq <= 0.0f)
				continue;

			// Continuous semitone index
			float semitoneFloat = 12.0f * std::log2(freq / referenceFreq);

			// Quantized semitone
			int semitone = static_cast<int>(std::floor(semitoneFloat + 0.5f));

			// Group by resolution
			int groupIndex = semitone / semitoneResolution;

			// Accumulate energy (magnitude^2)
			float energy = fftMagnitude[k] * fftMagnitude[k];
			noteEnergy[groupIndex] += energy;
		}

		std::vector<NoteBin> result;
		result.reserve(noteEnergy.size());

		for (const auto& kv : noteEnergy)
		{
			result.push_back({ kv.first, kv.second });
		}

		return result;
	}

	// Convert grouped semitone index -> center frequency
	inline float noteBinToFreq(int groupIndex, int resolution, float referenceFreq = 440.0f)
	{
		int semitone = groupIndex * resolution;
		return referenceFreq * std::pow(2.0f, semitone / 12.0f);
	}

	// Inverse: create FFT magnitude array from note bins
	std::vector<float> noteBinsToFFT(
		const std::vector<NoteBin>& noteBins,
		float sampleRate,
		int fftSize,
		int semitoneResolution = 1,
		float referenceFreq = 440.0f
	)
	{
		int numBins = fftSize / 2 + 1;
		std::vector<float> fftMagnitude(numBins, 0.0f);

		if (noteBins.empty())
			return fftMagnitude;

		// Sort noteBins by index
		std::vector<NoteBin> sortedBins = noteBins;
		std::sort(sortedBins.begin(), sortedBins.end(),
			[](const NoteBin& a, const NoteBin& b) { return a.index < b.index; });

		// Precompute center frequencies and magnitudes
		std::vector<float> binFreqs(sortedBins.size());
		std::vector<float> binMagnitudes(sortedBins.size());
		for (size_t i = 0; i < sortedBins.size(); ++i)
		{
			binFreqs[i] = noteBinToFreq(sortedBins[i].index, semitoneResolution, referenceFreq);
			binMagnitudes[i] = std::sqrt(sortedBins[i].energy); // energy -> magnitude
		}

		// Linear interpolation in log-frequency
		for (int k = 1; k < numBins; ++k) // skip DC
		{
			float f = k * sampleRate / fftSize;
			if (f <= 0.0f)
				continue;

			float logF = std::log(f);

			// Find surrounding bins
			size_t i = 0;
			while (i + 1 < binFreqs.size() && std::log(binFreqs[i + 1]) < logF)
				++i;

			if (i + 1 >= binFreqs.size())
			{
				fftMagnitude[k] = binMagnitudes.back();
			}
			else
			{
				float f1 = std::log(binFreqs[i]);
				float f2 = std::log(binFreqs[i + 1]);
				float m1 = binMagnitudes[i];
				float m2 = binMagnitudes[i + 1];

				float t = (logF - f1) / (f2 - f1);
				fftMagnitude[k] = m1 + t * (m2 - m1);
			}
		}

		return fftMagnitude;
	}

	// Shift FFT magnitude spectrum by shiftHz (can be positive or negative)
	std::vector<float> shiftFftMagnitudeHz(
		const std::vector<float>& inMagnitude, // N/2 + 1
		float sampleRate,
		int fftSize,
		float shiftHz
	)
	{
		const int numBins = fftSize / 2 + 1;
		const float binHz = sampleRate / fftSize;

		std::vector<float> outMagnitude(numBins, 0.0f);

		if (shiftHz == 0.0f)
			return inMagnitude;

		for (int k = 0; k < numBins; ++k)
		{
			// Target frequency of output bin
			float targetFreq = k * binHz;

			// Source frequency before shift
			float sourceFreq = targetFreq - shiftHz;

			// Out of range → zero
			if (sourceFreq < 0.0f)
			{
				outMagnitude[k] = inMagnitude[1];
			}		
				
			if (sourceFreq > sampleRate * 0.5f)
			{
				outMagnitude[k] = inMagnitude.back();
			}

			// Convert source frequency to fractional bin index
			float srcIndex = sourceFreq / binHz;

			int i0 = static_cast<int>(std::floor(srcIndex));
			int i1 = i0 + 1;

			if (i0 < 0 || i1 >= numBins)
				continue;

			float frac = srcIndex - i0;

			// Linear interpolation
			float v0 = inMagnitude[i0];
			float v1 = inMagnitude[i1];
			outMagnitude[k] = v0 + frac * (v1 - v0);
		}

		return outMagnitude;
	}

	std::vector<float> shiftFftMagnitudeMul(
		const std::vector<float>& inMagnitude, // N/2 + 1
		float sampleRate,
		int fftSize,
		float multiplier
	)
	{
		const int numBins = fftSize / 2 + 1;
		const float binHz = sampleRate / fftSize;

		std::vector<float> outMagnitude(numBins, 0.0f);

		if (multiplier <= 0.0f || multiplier == 1.0f)
			return inMagnitude;

		for (int k = 0; k < numBins; ++k)
		{
			// Target frequency of output bin
			float targetFreq = k * binHz;

			// Source frequency (scaled)
			float sourceFreq = targetFreq / multiplier;

			// Clamp low
			if (sourceFreq < 0.0f)
			{
				outMagnitude[k] = inMagnitude[1];
				continue;
			}

			// Clamp high
			if (sourceFreq > sampleRate * 0.5f)
			{
				outMagnitude[k] = inMagnitude.back();
				continue;
			}

			// Convert source frequency to fractional bin index
			float srcIndex = sourceFreq / binHz;

			int i0 = static_cast<int>(std::floor(srcIndex));
			int i1 = i0 + 1;

			if (i0 < 0 || i1 >= numBins)
				continue;

			float frac = srcIndex - i0;

			// Linear interpolation
			float v0 = inMagnitude[i0];
			float v1 = inMagnitude[i1];
			outMagnitude[k] = v0 + frac * (v1 - v0);
		}

		return outMagnitude;
	}

	void apply24dBButterworth(
		std::vector<float>& spectrumMultipliers,
		double sampleRate,
		int fftSize,
		float cutoffHz,
		bool highPass)
	{
		const int numBins = static_cast<int>(spectrumMultipliers.size());

		for (int bin = 0; bin < numBins; ++bin)
		{
			const double freq = (double)bin * sampleRate / fftSize;

			if (freq <= 0.0)
				continue;

			const double ratio = highPass ? (cutoffHz / freq)
				: (freq / cutoffHz);

			// 4th order Butterworth → 24 dB/oct
			const double magnitude = 1.0 / std::sqrt(1.0 + std::pow(ratio, 8.0));

			const double adjustment = (1.0f - spectrumMultipliers[bin]) * (1.0f - magnitude);

			spectrumMultipliers[bin] += static_cast<float>(adjustment);
		}
	}
	
	//==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

	enum class SpectrumSlot
	{
		SourceA,
		SourceB,
		SourceC,
		Target,
		COUNT
	};

	/** Identifies which published spectrum copy should be read by copySpectrumSnapshot.
		The first four entries are the stored input spectra; the Runtime entries are transformed
		spectra used by the processor, with RuntimeFilter representing the final filter curve.
	*/
	enum class SpectrumSnapshot
	{
		SourceA,         ///< Stored source A spectrum before frequency shift and resolution conversion.
		SourceB,         ///< Stored source B spectrum before frequency shift and resolution conversion.
		SourceC,         ///< Stored source C spectrum before frequency shift and resolution conversion.
		Target,          ///< Stored target spectrum before resolution conversion.
		RuntimeSourceA,  ///< Source A after frequency shift and resolution conversion, as displayed.
		RuntimeSourceB,  ///< Source B after frequency shift and resolution conversion, as displayed.
		RuntimeSourceC,  ///< Source C after frequency shift and resolution conversion, as displayed.
		RuntimeTarget,   ///< Target after resolution conversion, as displayed.
		RuntimeFilter    ///< Calculated filter curve after blend, amount, and filter processing.
	};

	/**
		Queues a validated spectrum for application by processBlock and updates the matching APVTS
		binary property for project persistence. Returns false if the spectrum has the wrong bin count
		or that slot's lock-free mailbox is already occupied. Empty input clears the selected spectrum.
	*/
	bool loadSpectrumFromFile(SpectrumSlot slot, const std::vector<float>& spectrum)
	{
		const auto index = static_cast<size_t>(slot);
		if (index >= m_spectrumLoadMailboxes.size() || (!spectrum.empty() && spectrum.size() != getNumBins()))
		{
			return false;
		}

		if (!m_spectrumLoadMailboxes[index].submit(spectrum))
		{
			return false;
		}
		m_pendingSpectrumLoadFlags.fetch_or(1u << index, std::memory_order_release);

		const auto propertyName = getSpectrumPropertyName(slot);
		if (spectrum.empty())
		{
			apvts.state.removeProperty(propertyName, nullptr);
		}
		else
		{
			juce::MemoryBlock block(spectrum.data(), spectrum.size() * sizeof(float));
			apvts.state.setProperty(propertyName, block, nullptr);
		}

		return true;
	}

	/** Copies a consistent, thread-safe spectrum snapshot into caller-owned storage.
		Call from the editor/message thread; do not use the allocating destination on the audio thread.
	*/
	bool copySpectrumSnapshot(SpectrumSnapshot snapshot, std::vector<float>& destination) const
	{
		const auto index = static_cast<size_t>(snapshot);
		return index < m_spectrumSnapshots.size() && m_spectrumSnapshots[index].copyTo(destination);
	}

	using APVTS = juce::AudioProcessorValueTreeState;
	static APVTS::ParameterLayout createParameterLayout();

	APVTS apvts{ *this, nullptr, "Parameters", createParameterLayout() };

	//==============================================================================
	int getNumBins() const
	{
		return m_fftSize / 2 + 1;
	}
	int getFFTSize() const
	{
		return m_fftSize;
	}
	void clearSpectrum(SpectrumSlot slot)
	{
		const auto index = static_cast<size_t>(slot);
		if (index < m_clearSpectrumFlags.size())
			m_clearSpectrumFlags[index].store(true);
	}

private:
	static constexpr size_t m_spectrumBinCapacity = 4096 / 2 + 1;

	// Fixed-capacity single-producer/single-consumer handoff: the editor submits, processBlock consumes.
	// The state transitions prevent either thread from accessing the sample array while the other writes it.
	class SpectrumLoadMailbox
	{
	public:
		bool submit(const std::vector<float>& spectrum)
		{
			if (spectrum.size() > m_spectrumBinCapacity)
			{
				return false;
			}

			unsigned char expectedState = 0;
			if (!m_state.compare_exchange_strong(expectedState, 1, std::memory_order_acquire))
			{
				return false;
			}

			m_size = spectrum.size();
			std::copy(spectrum.begin(), spectrum.end(), m_values.begin());
			m_state.store(2, std::memory_order_release);
			return true;
		}

		bool consume(std::vector<float>& destination)
		{
			unsigned char expectedState = 2;
			if (!m_state.compare_exchange_strong(expectedState, 3, std::memory_order_acquire))
			{
				return false;
			}

			destination.assign(m_values.begin(), m_values.begin() + m_size);
			m_state.store(0, std::memory_order_release);
			return true;
		}

	private:
		std::array<float, m_spectrumBinCapacity> m_values{};
		size_t m_size = 0;
		std::atomic<unsigned char> m_state{ 0 };
	};

	// Atomic samples plus a sequence counter let the audio thread publish without locking while the
	// editor retries if it observes a snapshot being updated.
	class SpectrumSnapshotBuffer
	{
	public:
		void publish(const std::vector<float>& spectrum)
		{
			if (spectrum.size() > m_spectrumBinCapacity)
			{
				return;
			}

			m_sequence.fetch_add(1, std::memory_order_acq_rel);
			for (size_t i = 0; i < spectrum.size(); ++i)
			{
				m_values[i].store(spectrum[i], std::memory_order_relaxed);
			}
			m_size.store(spectrum.size(), std::memory_order_relaxed);
			m_sequence.fetch_add(1, std::memory_order_release);
		}

		bool copyTo(std::vector<float>& destination) const
		{
			for (;;)
			{
				const auto sequence = m_sequence.load(std::memory_order_acquire);
				if ((sequence & 1u) != 0)
				{
					continue;
				}

				const auto size = m_size.load(std::memory_order_relaxed);
				destination.resize(size);
				for (size_t i = 0; i < size; ++i)
				{
					destination[i] = m_values[i].load(std::memory_order_relaxed);
				}

				if (sequence == m_sequence.load(std::memory_order_acquire))
				{
					return true;
				}
			}
		}

	private:
		std::array<std::atomic<float>, m_spectrumBinCapacity> m_values{};
		std::atomic<size_t> m_size{ 0 };
		std::atomic<unsigned int> m_sequence{ 0 };
	};

	static const char* getSpectrumPropertyName(SpectrumSlot slot)
	{
		switch (slot)
		{
		case SpectrumSlot::SourceA: return "SourceSpectrumData";
		case SpectrumSlot::SourceB: return "SourceSpectrum2Data";
		case SpectrumSlot::SourceC: return "SourceSpectrum3Data";
		case SpectrumSlot::Target: return "TargetSpectrumData";
		case SpectrumSlot::COUNT: return "";
		}

		return "";
	}

	void publishSpectrumSnapshots()
	{
		m_spectrumSnapshots[static_cast<size_t>(SpectrumSnapshot::SourceA)].publish(m_spectrums[static_cast<size_t>(SpectrumSlot::SourceA)]);
		m_spectrumSnapshots[static_cast<size_t>(SpectrumSnapshot::SourceB)].publish(m_spectrums[static_cast<size_t>(SpectrumSlot::SourceB)]);
		m_spectrumSnapshots[static_cast<size_t>(SpectrumSnapshot::SourceC)].publish(m_spectrums[static_cast<size_t>(SpectrumSlot::SourceC)]);
		m_spectrumSnapshots[static_cast<size_t>(SpectrumSnapshot::Target)].publish(m_spectrums[static_cast<size_t>(SpectrumSlot::Target)]);
		for (size_t slotIndex = 0; slotIndex < m_runtimeSpectrums.size(); ++slotIndex)
		{
			const auto snapshotIndex = static_cast<size_t>(SpectrumSnapshot::RuntimeSourceA) + slotIndex;
			m_spectrumSnapshots[snapshotIndex].publish(m_runtimeSpectrums[slotIndex]);
		}
		m_spectrumSnapshots[static_cast<size_t>(SpectrumSnapshot::RuntimeFilter)].publish(m_filterSpectrumRuntime);
	}

	//==============================================================================
	/** fftSize must be a power of two (e.g. 512, 1024, 2048, 4096) */
	static constexpr int m_fftSize = 4096;

	void storeSpectrum(SpectrumSlot slot)
	{
		const auto index = static_cast<size_t>(slot);
		if (index >= m_spectrums.size())
			return;

		const auto* detectedSpectrum = m_spectrumDetectors[index][0].getSpectrum();
		auto& spectrum = m_spectrums[index];
		spectrum.assign(detectedSpectrum, detectedSpectrum + getNumBins());
		juce::MemoryBlock block(spectrum.data(), spectrum.size() * sizeof(float));
		apvts.state.setProperty(getSpectrumPropertyName(slot), block, nullptr);
	}
	void loadSpectrum(SpectrumSlot slot)
	{
		const auto index = static_cast<size_t>(slot);
		if (index >= m_spectrums.size())
			return;

		const auto propertyName = getSpectrumPropertyName(slot);
		if (!apvts.state.hasProperty(propertyName))
			return;

		auto* block = apvts.state.getProperty(propertyName).getBinaryData();
		if (block == nullptr)
			return;

		auto& spectrum = m_spectrums[index];
		const size_t numFloats = block->getSize() / sizeof(float);
		spectrum.resize(numFloats);
		std::memcpy(spectrum.data(), block->getData(), block->getSize());
	}
	void updateRuntimeSpectrum(SpectrumSlot slot, const float frequencyShift, const float resolution)
	{
		const auto index = static_cast<size_t>(slot);
		const auto& spectrum = m_spectrums[index];
		std::vector<NoteBin> noteBins;
		if (slot == SpectrumSlot::Target)
		{
			noteBins = fftToNoteBins(spectrum, getSampleRate(), getFFTSize(), resolution);
		}
		else
		{
			const auto shiftedSpectrum = shiftFftMagnitudeMul(spectrum, getSampleRate(), getFFTSize(), frequencyShift);
			noteBins = fftToNoteBins(shiftedSpectrum, getSampleRate(), getFFTSize(), resolution);
		}

		auto& runtimeSpectrum = m_runtimeSpectrums[index];  
		runtimeSpectrum = noteBinsToFFT(noteBins, getSampleRate(), getFFTSize(), resolution);

		const auto snapshotIndex = static_cast<size_t>(SpectrumSnapshot::RuntimeSourceA) + index;
		m_spectrumSnapshots[snapshotIndex].publish(runtimeSpectrum);
	}
	void updateFilterSpectrum(const float ammount, const float highpassFilter, const float lowPassFilter, const float blend)
	{
		const auto& sourceSpectrumA = m_runtimeSpectrums[static_cast<size_t>(SpectrumSlot::SourceA)];
		const auto& sourceSpectrumB = m_runtimeSpectrums[static_cast<size_t>(SpectrumSlot::SourceB)];
		const auto& sourceSpectrumC = m_runtimeSpectrums[static_cast<size_t>(SpectrumSlot::SourceC)];
		const auto& targetSpectrum = m_runtimeSpectrums[static_cast<size_t>(SpectrumSlot::Target)];

		// Clear the filter spectrum runtime vector and resize it to match the source spectrum size
		m_filterSpectrumRuntime.clear();
		m_filterSpectrumRuntime.resize(sourceSpectrumA.size());

		if (targetSpectrum.empty())
		{
			return;
		}

		if (sourceSpectrumA.empty())
		{
			return;
		}
		
		// Match target to Spactrum A
		if (sourceSpectrumB.empty())
		{
			const float ammountMultiplier = 0.01f * ammount;
			
			for (int i = 0; i < sourceSpectrumA.size(); i++)
			{
				const float dbA = juce::Decibels::gainToDecibels(sourceSpectrumA[i]);
				const float dbB = juce::Decibels::gainToDecibels(targetSpectrum[i]);
				m_filterSpectrumRuntime[i] = juce::Decibels::decibelsToGain(ammountMultiplier * (dbA - dbB));
			}
		}
		// Match target to blend between spectrum A and B
		else if (!sourceSpectrumB.empty() && sourceSpectrumC.empty())
		{
			const float ammountMultiplier = 0.01f * ammount;
			const float blendMultiplier = 0.01f * blend;
			
			for (int i = 0; i < sourceSpectrumA.size(); i++)
			{
				const float dbSourceA = juce::Decibels::gainToDecibels(sourceSpectrumA[i]);
				const float dbSourceB = juce::Decibels::gainToDecibels(sourceSpectrumB[i]);

				const float dbA = dbSourceA + blendMultiplier * (dbSourceB - dbSourceA);
				const float dbB = juce::Decibels::gainToDecibels(targetSpectrum[i]);
				m_filterSpectrumRuntime[i] = juce::Decibels::decibelsToGain(ammountMultiplier * (dbA - dbB));
			}
		}
		// Match target to blend between spectrum A, B and C
		else if (!sourceSpectrumB.empty() && !sourceSpectrumC.empty())
		{
			const float ammountMultiplier = 0.01f * ammount;
			const float blendMultiplier = 0.01f * blend;
			
			for (int i = 0; i < sourceSpectrumA.size(); i++)
			{
				const float dbSourceA = juce::Decibels::gainToDecibels(sourceSpectrumA[i]);
				const float dbSourceB = juce::Decibels::gainToDecibels(sourceSpectrumB[i]);
				const float dbSourceC = juce::Decibels::gainToDecibels(sourceSpectrumC[i]);

				float dbA = 0.0;;
				if (blendMultiplier < 0.5f)
				{
					const float blendAB = blendMultiplier * 2.0f;
					dbA = dbSourceA + blendAB * (dbSourceB - dbSourceA);
				}
				else
				{
					const float blendBC = (blendMultiplier - 0.5f) * 2.0f;
					dbA = dbSourceB + blendBC * (dbSourceC - dbSourceB);
				}
				
				const float dbB = juce::Decibels::gainToDecibels(targetSpectrum[i]);
				m_filterSpectrumRuntime[i] = juce::Decibels::decibelsToGain(ammountMultiplier * (dbA - dbB));
			}
		}
		else
		{
			return;
		}

		apply24dBButterworth(m_filterSpectrumRuntime, getSampleRate(), getFFTSize(), highpassFilter, true);
		apply24dBButterworth(m_filterSpectrumRuntime, getSampleRate(), getFFTSize(), lowPassFilter, false);
		m_spectrumSnapshots[static_cast<size_t>(SpectrumSnapshot::RuntimeFilter)].publish(m_filterSpectrumRuntime);
	}

	std::array<std::array<SpectrumMatchFFTDetect, N_CHANNELS>, static_cast<size_t>(SpectrumSlot::COUNT)> m_spectrumDetectors{{
		{ SpectrumMatchFFTDetect(m_fftSize), SpectrumMatchFFTDetect(m_fftSize) },
		{ SpectrumMatchFFTDetect(m_fftSize), SpectrumMatchFFTDetect(m_fftSize) },
		{ SpectrumMatchFFTDetect(m_fftSize), SpectrumMatchFFTDetect(m_fftSize) },
		{ SpectrumMatchFFTDetect(m_fftSize), SpectrumMatchFFTDetect(m_fftSize) }
	}};

	std::array<SpectrumMatchFFTApply, N_CHANNELS> m_spectrumApply{
		SpectrumMatchFFTApply(m_fftSize),
		SpectrumMatchFFTApply(m_fftSize)
	};

	std::array<juce::AudioParameterBool*, static_cast<size_t>(SpectrumSlot::COUNT)> m_learnSpectrumButtons;
	std::array<std::atomic<float>*, Parameters::COUNT> m_parameters;
	std::array<float, Parameters::COUNT> m_parametersValues;

	std::array<std::vector<float>, static_cast<size_t>(SpectrumSlot::COUNT)> m_spectrums;

	std::array<SpectrumLoadMailbox, static_cast<size_t>(SpectrumSlot::COUNT)> m_spectrumLoadMailboxes;
	std::atomic<unsigned int> m_pendingSpectrumLoadFlags{ 0 };
	std::array<SpectrumSnapshotBuffer, 9> m_spectrumSnapshots;

	std::array<std::vector<float>, static_cast<size_t>(SpectrumSlot::COUNT)> m_runtimeSpectrums;
	std::vector<float> m_filterSpectrumRuntime;

	std::array<bool, static_cast<size_t>(SpectrumSlot::COUNT)> m_learnSpectrumLast{};
	std::array<std::atomic_bool, static_cast<size_t>(SpectrumSlot::COUNT)> m_clearSpectrumFlags{};

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectrumMatchFFTAudioProcessor)
};
