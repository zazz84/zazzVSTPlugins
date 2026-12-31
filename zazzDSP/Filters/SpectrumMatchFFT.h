#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstring>
#include <map>
#include <utility>
#include <vector>

#include <JuceHeader.h>

namespace zazzDSP
{
	class SpectrumMatchFFT
	{
	public:
		enum class SpectrumSlot
		{
			SourceA,
			SourceB,
			SourceC,
			Target,
			COUNT
		};

		enum class SpectrumSnapshot
		{
			SourceA,
			SourceB,
			SourceC,
			Target,
			RuntimeSourceA,
			RuntimeSourceB,
			RuntimeSourceC,
			RuntimeTarget,
			RuntimeFilter,
			COUNT
		};

		static constexpr int defaultFFTSize = 4096;
		static constexpr int maximumFFTSize = 16384;
		static constexpr size_t maximumBinCount = static_cast<size_t>(maximumFFTSize / 2 + 1);
		static constexpr size_t slotCount = static_cast<size_t>(SpectrumSlot::COUNT);
		static constexpr size_t snapshotCount = static_cast<size_t>(SpectrumSnapshot::COUNT);

		explicit SpectrumMatchFFT(int fftSizeInSamples, juce::ValueTree state = {}, size_t instanceIndex = 0)
			: m_fftSize(fftSizeInSamples),
			  m_numBins(fftSizeInSamples / 2 + 1),
			  m_state(std::move(state)),
			  m_instanceIndex(instanceIndex)
		{
			jassert(juce::isPowerOfTwo(fftSizeInSamples));
			rebuildDetectors();
			for (auto& spectrum : m_spectrums)
				spectrum.reserve(static_cast<size_t>(m_numBins));
			for (auto& spectrum : m_runtimeSpectrums)
				spectrum.reserve(static_cast<size_t>(m_numBins));
			m_filterSpectrumRuntime.reserve(static_cast<size_t>(m_numBins));
		}

		int getFFTSize() const { return m_fftSize; }
		int getNumBins() const { return m_numBins; }
		int getLatencyInSamples() const { return m_fftSize; }
		void setState(juce::ValueTree state) { m_state = std::move(state); }

		bool setFFTSize(int fftSizeInSamples, bool preserveStoredSpectrums = true)
		{
			if (fftSizeInSamples == m_fftSize)
				return false;
			jassert(juce::isPowerOfTwo(fftSizeInSamples));
			if (preserveStoredSpectrums)
				saveSpectrumsToState();
			m_fftSize = fftSizeInSamples;
			m_numBins = fftSizeInSamples / 2 + 1;
			rebuildDetectors();
			for (auto& spectrum : m_spectrums)
				spectrum.clear();
			for (auto& spectrum : m_runtimeSpectrums)
				spectrum.clear();
			m_filterSpectrumRuntime.clear();
			m_hasUpdated = false;
			m_learnSpectrumLast.fill(false);
			m_pendingLoadFlags.store(0, std::memory_order_release);
			m_clearFlags.store(0, std::memory_order_release);
			for (auto& mailbox : m_loadMailboxes)
				mailbox.reset();
			loadSpectrumsFromState(true);
			for (size_t slotIndex = 0; slotIndex < slotCount; ++slotIndex)
				m_spectrumSnapshots[static_cast<size_t>(SpectrumSnapshot::RuntimeSourceA) + slotIndex].publish({});
			m_spectrumSnapshots[static_cast<size_t>(SpectrumSnapshot::RuntimeFilter)].publish({});
			return true;
		}

		void prepare(double sampleRate)
		{
			m_sampleRate = sampleRate;
			for (auto& detector : m_detectors)
				detector->reset();
			m_hasUpdated = false;
		}

		void reset()
		{
			for (auto& detector : m_detectors)
				detector->reset();
		}

		bool loadSpectrumFromFile(SpectrumSlot slot, const std::vector<float>& spectrum)
		{
			const auto index = static_cast<size_t>(slot);
			if (index >= slotCount || (!spectrum.empty() && spectrum.size() != static_cast<size_t>(m_numBins)))
				return false;

			if (!m_loadMailboxes[index].submit(spectrum))
				return false;
			m_pendingLoadFlags.fetch_or(1u << index, std::memory_order_release);
			writeSpectrumToState(slot, spectrum);
			return true;
		}

		void loadSpectrumsFromState(bool applyImmediately = false)
		{
			for (size_t slotIndex = 0; slotIndex < slotCount; ++slotIndex)
			{
				const auto slot = static_cast<SpectrumSlot>(slotIndex);
				const auto propertyName = getSpectrumPropertyName(slot);
				if (!m_state.hasProperty(propertyName))
				{
					if (applyImmediately)
					{
						m_spectrums[slotIndex].clear();
						m_spectrumDirty[slotIndex] = true;
						m_spectrumSnapshots[slotIndex].publish({});
					}
					else
						loadSpectrumFromFile(slot, {});
					continue;
				}

				auto* block = m_state.getProperty(propertyName).getBinaryData();
				if (block == nullptr || block->getSize() % sizeof(float) != 0)
					continue;

				std::vector<float> spectrum(block->getSize() / sizeof(float));
				std::memcpy(spectrum.data(), block->getData(), block->getSize());
				if (spectrum.size() != static_cast<size_t>(m_numBins) && spectrum.size() >= 2
					&& spectrum.size() <= maximumBinCount)
				{
					std::vector<float> resizedSpectrum(static_cast<size_t>(m_numBins));
					for (int bin = 0; bin < m_numBins; ++bin)
					{
						const float sourcePosition = static_cast<float>(bin)
							* static_cast<float>(spectrum.size() - 1) / static_cast<float>(m_numBins - 1);
						const auto lowerBin = static_cast<size_t>(sourcePosition);
						const auto upperBin = std::min(lowerBin + 1, spectrum.size() - 1);
						resizedSpectrum[static_cast<size_t>(bin)] = juce::jmap(sourcePosition - static_cast<float>(lowerBin),
							spectrum[lowerBin], spectrum[upperBin]);
					}
					spectrum = std::move(resizedSpectrum);
				}
				if (applyImmediately)
				{
					if (spectrum.size() != static_cast<size_t>(m_numBins))
						continue;
					m_spectrums[slotIndex] = std::move(spectrum);
					m_spectrumDirty[slotIndex] = true;
					m_spectrumSnapshots[slotIndex].publish(m_spectrums[slotIndex]);
					writeSpectrumToState(slot, m_spectrums[slotIndex]);
				}
				else
					loadSpectrumFromFile(slot, spectrum);
			}
		}

		void saveSpectrumsToState()
		{
			for (size_t slotIndex = 0; slotIndex < slotCount; ++slotIndex)
			{
				std::vector<float> spectrum;
				copySpectrumSnapshot(static_cast<SpectrumSnapshot>(slotIndex), spectrum);
				if (!spectrum.empty())
					writeSpectrumToState(static_cast<SpectrumSlot>(slotIndex), spectrum);
			}
		}

		bool copySpectrumSnapshot(SpectrumSnapshot snapshot, std::vector<float>& destination) const
		{
			const auto index = static_cast<size_t>(snapshot);
			return index < snapshotCount && m_spectrumSnapshots[index].copyTo(destination);
		}

		void clearSpectrum(SpectrumSlot slot)
		{
			const auto index = static_cast<size_t>(slot);
			if (index >= slotCount)
				return;

			m_state.removeProperty(getSpectrumPropertyName(slot), nullptr);
			m_clearFlags.fetch_or(1u << index, std::memory_order_release);
		}

	private:
		void applyPendingSpectrumChanges()
		{
			const auto clearFlags = m_clearFlags.exchange(0, std::memory_order_acquire);
			const auto pendingFlags = m_pendingLoadFlags.exchange(0, std::memory_order_acquire);
			for (size_t slotIndex = 0; slotIndex < slotCount; ++slotIndex)
			{
				const auto bit = 1u << slotIndex;
				if ((clearFlags & bit) != 0)
				{
					m_spectrums[slotIndex].clear();
					m_runtimeSpectrums[slotIndex].clear();
					m_spectrumDirty[slotIndex] = true;
					m_spectrumSnapshots[slotIndex].publish({});
				}
				if ((pendingFlags & bit) != 0)
				{
					std::vector<float> spectrum;
					if (m_loadMailboxes[slotIndex].consume(spectrum))
					{
						m_spectrums[slotIndex] = std::move(spectrum);
						m_spectrumDirty[slotIndex] = true;
						m_spectrumSnapshots[slotIndex].publish(m_spectrums[slotIndex]);
					}
				}
			}
		}

	public:
	const std::vector<float>& getSpectrum(SpectrumSlot slot) const
		{
			return m_spectrums[static_cast<size_t>(slot)];
		}

		const std::vector<float>& getRuntimeSpectrum(SpectrumSlot slot) const
		{
			return m_runtimeSpectrums[static_cast<size_t>(slot)];
		}

		const std::vector<float>& getFilterSpectrumRuntime() const
		{
			return m_filterSpectrumRuntime;
		}

		std::array<bool, slotCount> processLearningBlock(const juce::AudioBuffer<float>& buffer,
			const std::array<bool, slotCount>& learningStates)
		{
			applyPendingSpectrumChanges();
			std::array<bool, slotCount> spectrumChanged{};
			const int numChannels = buffer.getNumChannels();
			for (size_t slotIndex = 0; slotIndex < slotCount; ++slotIndex)
			{
				if (learningStates[slotIndex] && numChannels > 0)
				{
					for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
					{
						float monoSample = 0.0f;
						for (int channel = 0; channel < numChannels; ++channel)
							monoSample += buffer.getReadPointer(channel)[sample];
						m_detectors[slotIndex]->processSample(monoSample / static_cast<float>(numChannels));
					}
				}
				else if (!learningStates[slotIndex] && m_learnSpectrumLast[slotIndex])
				{
					const auto* detectedSpectrum = m_detectors[slotIndex]->getSpectrum();
					auto& spectrum = m_spectrums[slotIndex];
					spectrum.assign(detectedSpectrum, detectedSpectrum + m_numBins);
					m_spectrumDirty[slotIndex] = true;
					m_spectrumSnapshots[slotIndex].publish(spectrum);
					spectrumChanged[slotIndex] = true;
				}

				m_learnSpectrumLast[slotIndex] = learningStates[slotIndex];
			}
			return spectrumChanged;
		}

		bool update(float frequencyShift, float resolution, float amount,
			float highPassFilter, float lowPassFilter, float blend, float volumeDecibels)
		{
			bool changed = false;
			for (size_t slotIndex = 0; slotIndex < slotCount; ++slotIndex)
			{
				const auto slot = static_cast<SpectrumSlot>(slotIndex);
				const bool parametersChanged = !m_hasUpdated || resolution != m_lastResolution ||
					(slot != SpectrumSlot::Target && frequencyShift != m_lastFrequencyShift);
				if (m_spectrumDirty[slotIndex] || parametersChanged)
				{
					updateRuntimeSpectrum(slot, frequencyShift, resolution);
					m_spectrumDirty[slotIndex] = false;
					m_spectrumSnapshots[static_cast<size_t>(SpectrumSnapshot::RuntimeSourceA) + slotIndex]
						.publish(m_runtimeSpectrums[slotIndex]);
					changed = true;
				}
			}

			if (!m_hasUpdated || changed || amount != m_lastAmount || highPassFilter != m_lastHighPassFilter ||
				lowPassFilter != m_lastLowPassFilter || blend != m_lastBlend || volumeDecibels != m_lastVolumeDecibels)
			{
				updateFilterSpectrum(amount, highPassFilter, lowPassFilter, blend, volumeDecibels);
				m_spectrumSnapshots[static_cast<size_t>(SpectrumSnapshot::RuntimeFilter)].publish(m_filterSpectrumRuntime);
				changed = true;
			}

			m_lastFrequencyShift = frequencyShift;
			m_lastResolution = resolution;
			m_lastAmount = amount;
			m_lastHighPassFilter = highPassFilter;
			m_lastLowPassFilter = lowPassFilter;
			m_lastBlend = blend;
			m_lastVolumeDecibels = volumeDecibels;
			m_hasUpdated = true;
			return changed;
		}

	private:
		class Detector
		{
		public:
			explicit Detector(int fftSize)
				: m_fftSize(fftSize), m_fftOrder(static_cast<int>(std::log2(fftSize))),
				  m_hopSize(fftSize / 4), m_numBins(fftSize / 2 + 1), m_fft(m_fftOrder),
				  m_window(fftSize + 1, juce::dsp::WindowingFunction<float>::hann, false),
				  m_inputFifo(static_cast<size_t>(fftSize)), m_fftData(static_cast<size_t>(fftSize * 2)),
				  m_detectedSpectrumSum(static_cast<size_t>(m_numBins), 0.0f),
				  m_averageSpectrum(static_cast<size_t>(m_numBins), 0.0f)
			{
				reset();
			}

			void reset()
			{
				m_count = 0;
				m_pos = 0;
				m_processSpectrumCount = 0;
				std::fill(m_inputFifo.begin(), m_inputFifo.end(), 0.0f);
				std::fill(m_detectedSpectrumSum.begin(), m_detectedSpectrumSum.end(), 0.0f);
			}

			void processSample(float sample)
			{
				m_inputFifo[static_cast<size_t>(m_pos)] = sample;
				if (++m_pos == m_fftSize)
					m_pos = 0;
				if (++m_count == m_hopSize)
				{
					m_count = 0;
					processFrame();
				}
			}

			const float* getSpectrum()
			{
				if (m_processSpectrumCount == 0)
				{
					std::fill(m_averageSpectrum.begin(), m_averageSpectrum.end(), 0.0f);
					return m_averageSpectrum.data();
				}

				const float normalisationFactor = 1.0f / static_cast<float>(m_processSpectrumCount * m_fftSize);
				for (int bin = 0; bin < m_numBins; ++bin)
					m_averageSpectrum[static_cast<size_t>(bin)] = normalisationFactor * m_detectedSpectrumSum[static_cast<size_t>(bin)];
				return m_averageSpectrum.data();
			}

		private:
			void processFrame()
			{
				float* fftData = m_fftData.data();
				std::memcpy(fftData, m_inputFifo.data() + m_pos, static_cast<size_t>(m_fftSize - m_pos) * sizeof(float));
				if (m_pos > 0)
					std::memcpy(fftData + m_fftSize - m_pos, m_inputFifo.data(), static_cast<size_t>(m_pos) * sizeof(float));

				m_window.multiplyWithWindowingTable(fftData, m_fftSize);
				m_fft.performRealOnlyForwardTransform(fftData, true);
				auto* complexData = reinterpret_cast<std::complex<float>*>(fftData);
				++m_processSpectrumCount;
				for (int bin = 0; bin < m_numBins; ++bin)
				{
					const auto index = static_cast<size_t>(bin);
					m_detectedSpectrumSum[index] += std::abs(complexData[index]);
				}
			}

			const int m_fftSize;
			const int m_fftOrder;
			const int m_hopSize;
			const int m_numBins;
			juce::dsp::FFT m_fft;
			juce::dsp::WindowingFunction<float> m_window;
			int m_count = 0;
			int m_pos = 0;
			std::vector<float> m_inputFifo;
			std::vector<float> m_fftData;
			std::vector<float> m_detectedSpectrumSum;
			std::vector<float> m_averageSpectrum;
			int m_processSpectrumCount = 0;
		};

		juce::String getSpectrumPropertyName(SpectrumSlot slot) const
		{
			static constexpr const char* names[] = { "SourceSpectrumData", "SourceSpectrum2Data", "SourceSpectrum3Data", "TargetSpectrumData" };
			const auto index = static_cast<size_t>(slot);
			if (index >= slotCount)
				return {};
			return juce::String(names[index]) + (m_instanceIndex == 0 ? juce::String{} : juce::String(static_cast<int>(m_instanceIndex + 1)));
		}

		void writeSpectrumToState(SpectrumSlot slot, const std::vector<float>& spectrum)
		{
			const auto propertyName = getSpectrumPropertyName(slot);
			if (spectrum.empty())
				m_state.removeProperty(propertyName, nullptr);
			else
			{
				juce::MemoryBlock block(spectrum.data(), spectrum.size() * sizeof(float));
				m_state.setProperty(propertyName, block, nullptr);
			}
		}

		class SpectrumLoadMailbox
		{
		public:
			void reset() { m_state.store(0, std::memory_order_release); }

			bool submit(const std::vector<float>& spectrum)
			{
				if (spectrum.size() > maximumBinCount)
					return false;
				unsigned char expectedState = 0;
				if (!m_state.compare_exchange_strong(expectedState, 1, std::memory_order_acquire))
					return false;
				m_size = spectrum.size();
				std::copy(spectrum.begin(), spectrum.end(), m_values.begin());
				m_state.store(2, std::memory_order_release);
				return true;
			}

			bool consume(std::vector<float>& destination)
			{
				unsigned char expectedState = 2;
				if (!m_state.compare_exchange_strong(expectedState, 3, std::memory_order_acquire))
					return false;
				destination.assign(m_values.begin(), m_values.begin() + m_size);
				m_state.store(0, std::memory_order_release);
				return true;
			}

		private:
			std::array<float, maximumBinCount> m_values{};
			size_t m_size = 0;
			std::atomic<unsigned char> m_state{ 0 };
		};

		class SpectrumSnapshotBuffer
		{
		public:
			void publish(const std::vector<float>& spectrum)
			{
				if (spectrum.size() > maximumBinCount)
					return;
				m_sequence.fetch_add(1, std::memory_order_acq_rel);
				for (size_t i = 0; i < spectrum.size(); ++i)
					m_values[i].store(spectrum[i], std::memory_order_relaxed);
				m_size.store(spectrum.size(), std::memory_order_relaxed);
				m_sequence.fetch_add(1, std::memory_order_release);
			}

			bool copyTo(std::vector<float>& destination) const
			{
				for (;;)
				{
					const auto sequence = m_sequence.load(std::memory_order_acquire);
					if ((sequence & 1u) != 0)
						continue;
					const auto size = m_size.load(std::memory_order_relaxed);
					destination.resize(size);
					for (size_t i = 0; i < size; ++i)
						destination[i] = m_values[i].load(std::memory_order_relaxed);
					if (sequence == m_sequence.load(std::memory_order_acquire))
						return true;
				}
			}

		private:
			std::array<std::atomic<float>, maximumBinCount> m_values{};
			std::atomic<size_t> m_size{ 0 };
			std::atomic<unsigned int> m_sequence{ 0 };
		};

		static float magnitudeToDecibels(float magnitude)
		{
			return juce::Decibels::gainToDecibels(magnitude);
		}

		void updateRuntimeSpectrum(SpectrumSlot slot, float frequencyShift, float resolution)
		{
			const auto index = static_cast<size_t>(slot);
			const auto& spectrum = m_spectrums[index];
			auto& runtimeSpectrum = m_runtimeSpectrums[index];
			if (spectrum.empty())
			{
				runtimeSpectrum.clear();
				return;
			}

			std::vector<float> shiftedSpectrum;
			const std::vector<float>* inputSpectrum = &spectrum;
			if (slot != SpectrumSlot::Target && frequencyShift != 1.0f)
			{
				shiftedSpectrum.resize(static_cast<size_t>(m_numBins));
				const float binHz = static_cast<float>(m_sampleRate) / static_cast<float>(m_fftSize);
				for (int bin = 0; bin < m_numBins; ++bin)
				{
					const float sourceFrequency = static_cast<float>(bin) * binHz / frequencyShift;
					if (sourceFrequency > m_sampleRate * 0.5)
					{
						shiftedSpectrum[static_cast<size_t>(bin)] = spectrum.back();
						continue;
					}

					const float sourceIndex = sourceFrequency / binHz;
					const int lowerIndex = static_cast<int>(std::floor(sourceIndex));
					const int upperIndex = lowerIndex + 1;
					if (lowerIndex < 0 || upperIndex >= m_numBins)
						continue;

					const float fraction = sourceIndex - lowerIndex;
					const float lowerValue = spectrum[static_cast<size_t>(lowerIndex)];
					const float upperValue = spectrum[static_cast<size_t>(upperIndex)];
					shiftedSpectrum[static_cast<size_t>(bin)] = lowerValue + fraction * (upperValue - lowerValue);
				}
				inputSpectrum = &shiftedSpectrum;
			}

			struct NoteBin { int index; float energy; };
			std::map<int, float> noteEnergy;
			const float binHz = static_cast<float>(m_sampleRate) / static_cast<float>(m_fftSize);
			for (int bin = 1; bin < m_numBins; ++bin)
			{
				const float frequency = static_cast<float>(bin) * binHz;
				if (frequency <= 0.0f)
					continue;

				const float semitoneFloat = 12.0f * std::log2(frequency / 440.0f);
				const int semitone = static_cast<int>(std::floor(semitoneFloat + 0.5f));
				const int groupIndex = semitone / static_cast<int>(resolution);
				const float magnitude = (*inputSpectrum)[static_cast<size_t>(bin)];
				noteEnergy[groupIndex] += magnitude * magnitude;
			}

			std::vector<NoteBin> noteBins;
			noteBins.reserve(noteEnergy.size());
			for (const auto& entry : noteEnergy)
				noteBins.push_back({ entry.first, entry.second });

			runtimeSpectrum.assign(static_cast<size_t>(m_numBins), 0.0f);
			if (noteBins.empty())
				return;

			std::vector<float> centerFrequencies(noteBins.size());
			std::vector<float> magnitudes(noteBins.size());
			for (size_t i = 0; i < noteBins.size(); ++i)
			{
				const int semitone = noteBins[i].index * static_cast<int>(resolution);
				centerFrequencies[i] = 440.0f * std::pow(2.0f, semitone / 12.0f);
				magnitudes[i] = std::sqrt(noteBins[i].energy);
			}

			for (int bin = 1; bin < m_numBins; ++bin)
			{
				const float frequency = static_cast<float>(bin) * binHz;
				if (frequency <= 0.0f)
					continue;

				const float logFrequency = std::log(frequency);
				size_t lowerIndex = 0;
				while (lowerIndex + 1 < centerFrequencies.size() && std::log(centerFrequencies[lowerIndex + 1]) < logFrequency)
					++lowerIndex;

				if (lowerIndex + 1 >= centerFrequencies.size())
				{
					runtimeSpectrum[static_cast<size_t>(bin)] = magnitudes.back();
				}
				else
				{
					const float lowerFrequency = std::log(centerFrequencies[lowerIndex]);
					const float upperFrequency = std::log(centerFrequencies[lowerIndex + 1]);
					const float fraction = (logFrequency - lowerFrequency) / (upperFrequency - lowerFrequency);
					runtimeSpectrum[static_cast<size_t>(bin)] = magnitudes[lowerIndex] + fraction * (magnitudes[lowerIndex + 1] - magnitudes[lowerIndex]);
				}
			}
		}

		void apply24dBButterworth(std::vector<float>& spectrum, float cutoffHz, bool highPass)
		{
			for (int bin = 0; bin < static_cast<int>(spectrum.size()); ++bin)
			{
				const double frequency = static_cast<double>(bin) * m_sampleRate / m_fftSize;
				if (frequency <= 0.0)
					continue;
				const double ratio = highPass ? cutoffHz / frequency : frequency / cutoffHz;
				const double magnitude = 1.0 / std::sqrt(1.0 + std::pow(ratio, 8.0));
				const double adjustment = (1.0 - spectrum[static_cast<size_t>(bin)]) * (1.0 - magnitude);
				spectrum[static_cast<size_t>(bin)] += static_cast<float>(adjustment);
			}
		}

		void updateFilterSpectrum(float amount, float highPassFilter, float lowPassFilter, float blend, float volumeDecibels)
		{
			const auto& sourceA = m_runtimeSpectrums[static_cast<size_t>(SpectrumSlot::SourceA)];
			const auto& sourceB = m_runtimeSpectrums[static_cast<size_t>(SpectrumSlot::SourceB)];
			const auto& sourceC = m_runtimeSpectrums[static_cast<size_t>(SpectrumSlot::SourceC)];
			const auto& target = m_runtimeSpectrums[static_cast<size_t>(SpectrumSlot::Target)];
			m_filterSpectrumRuntime.clear();
			if (sourceA.empty() || target.empty())
				return;

			m_filterSpectrumRuntime.resize(sourceA.size());
			const float amountMultiplier = 0.01f * amount;
			const float blendMultiplier = 0.01f * blend;
			for (size_t bin = 0; bin < sourceA.size(); ++bin)
			{
				float sourceDb = magnitudeToDecibels(sourceA[bin]);
				if (!sourceB.empty() && sourceC.empty())
				{
					const float sourceBDb = magnitudeToDecibels(sourceB[bin]);
					sourceDb += blendMultiplier * (sourceBDb - sourceDb);
				}
				else if (!sourceB.empty() && !sourceC.empty())
				{
					const float sourceBDb = magnitudeToDecibels(sourceB[bin]);
					const float sourceCDb = magnitudeToDecibels(sourceC[bin]);
					if (blendMultiplier < 0.5f)
						sourceDb += (blendMultiplier * 2.0f) * (sourceBDb - sourceDb);
					else
					sourceDb = sourceBDb + ((blendMultiplier - 0.5f) * 2.0f) * (sourceCDb - sourceBDb);
				}

				const float targetDb = magnitudeToDecibels(target[bin]);
				m_filterSpectrumRuntime[bin] = juce::Decibels::decibelsToGain(amountMultiplier * (sourceDb - targetDb));
			}

			apply24dBButterworth(m_filterSpectrumRuntime, highPassFilter, true);
			apply24dBButterworth(m_filterSpectrumRuntime, lowPassFilter, false);
			const float volumeGain = juce::Decibels::decibelsToGain(volumeDecibels);
			for (auto& magnitude : m_filterSpectrumRuntime)
				magnitude *= volumeGain;
		}

		void rebuildDetectors()
		{
			m_detectors.clear();
			m_detectors.reserve(slotCount);
			for (size_t index = 0; index < slotCount; ++index)
				m_detectors.push_back(std::make_unique<Detector>(m_fftSize));
		}

		int m_fftSize;
		int m_numBins;
		juce::ValueTree m_state;
		const size_t m_instanceIndex;
		double m_sampleRate = 48000.0;
		std::vector<std::unique_ptr<Detector>> m_detectors;
		std::array<SpectrumLoadMailbox, slotCount> m_loadMailboxes;
		std::atomic<unsigned int> m_pendingLoadFlags{ 0 };
		std::atomic<unsigned int> m_clearFlags{ 0 };
		std::array<SpectrumSnapshotBuffer, snapshotCount> m_spectrumSnapshots;
		std::array<std::vector<float>, slotCount> m_spectrums;
		std::array<std::vector<float>, slotCount> m_runtimeSpectrums;
		std::array<bool, slotCount> m_spectrumDirty{};
		std::array<bool, slotCount> m_learnSpectrumLast{};
		std::vector<float> m_filterSpectrumRuntime;
		float m_lastFrequencyShift = 1.0f;
		float m_lastResolution = 1.0f;
		float m_lastAmount = 100.0f;
		float m_lastHighPassFilter = 20.0f;
		float m_lastLowPassFilter = 20000.0f;
		float m_lastBlend = 0.0f;
		float m_lastVolumeDecibels = 0.0f;
		bool m_hasUpdated = false;
	};
}
