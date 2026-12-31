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
#include <vector>

#include <JuceHeader.h>

#include "../../zazzDSP/Filters/SpectrumMatchFFT.h"
#include "SpectrumMatchFFTApply.h"

struct SharedEQCurvePoint
{
	float frequencyHz;
	float gainDb;
	bool controlsFftBins = false;
	int widthBins = 1;
};

struct ManualSpectrumFilterSettings
{
	float highPassFrequencyHz = 20.0f;
	int highPassSlopeDbPerOctave = 0;
	float lowPassFrequencyHz = 20000.0f;
	int lowPassSlopeDbPerOctave = 0;
};

class SharedEQCurveResource
{
public:
	static constexpr size_t curveSampleCount = 2049;
	static constexpr size_t fftBinCount = zazzDSP::SpectrumMatchFFT::maximumBinCount;
	static constexpr size_t fftSizeCount = 6;

	bool setPoints(const std::vector<SharedEQCurvePoint>& points, const ManualSpectrumFilterSettings& filterSettings,
		double sampleRate);
	bool copyPoints(std::vector<SharedEQCurvePoint>& points, ManualSpectrumFilterSettings& filterSettings) const;
	bool copyCurve(std::array<float, curveSampleCount>& curveDb,
		std::array<float, fftBinCount>& binSpecificGainDb, int fftSize, bool& active,
		ManualSpectrumFilterSettings& filterSettings) const;
	unsigned int getRevision() const noexcept { return m_revision.load(std::memory_order_acquire); }

private:
	mutable juce::CriticalSection m_pointsLock;
	std::vector<SharedEQCurvePoint> m_points;
	ManualSpectrumFilterSettings m_filterSettings;
	std::atomic<float> m_highPassFrequencyHz{ 20.0f };
	std::atomic<int> m_highPassSlopeDbPerOctave{ 0 };
	std::atomic<float> m_lowPassFrequencyHz{ 20000.0f };
	std::atomic<int> m_lowPassSlopeDbPerOctave{ 0 };
	std::array<std::atomic<float>, curveSampleCount> m_curveDb{};
	std::array<std::array<std::atomic<float>, fftBinCount>, fftSizeCount> m_binSpecificGainDb{};
	double m_sampleRate = 0.0;
	std::atomic<bool> m_active{ false };
	std::atomic<unsigned int> m_sequence{ 0 };
	std::atomic<unsigned int> m_revision{ 0 };
};

//==============================================================================
class SpectrumMatchFFTAudioProcessor  : public juce::AudioProcessor,
                                                    public juce::AudioProcessorValueTreeState::Listener,
                                                    private juce::AsyncUpdater
                            #if JucePlugin_Enable_ARA
                             , public juce::AudioProcessorARAExtension
                            #endif
{

public:
    //==============================================================================
    explicit SpectrumMatchFFTAudioProcessor(size_t matchInstanceCount = DEFAULT_MATCH_INSTANCES);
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











	
	//==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

	using SpectrumSlot = zazzDSP::SpectrumMatchFFT::SpectrumSlot;
	using SpectrumSnapshot = zazzDSP::SpectrumMatchFFT::SpectrumSnapshot;
	static constexpr size_t DEFAULT_MATCH_INSTANCES = 3;

	struct ManualSpectrumPoint
	{
		float frequencyHz;
		float gainDb;
		bool controlsFftBins = false;
		int widthBins = 1;
	};

	static juce::String getParameterID(Parameters parameter, size_t instanceIndex)
	{
		const auto baseName = paramsNames[static_cast<size_t>(parameter)];
		return juce::String(baseName) + (instanceIndex == 0
			? juce::String{} : juce::String(static_cast<int>(instanceIndex + 1)));
	}

	static juce::String getLearnParameterID(SpectrumSlot slot, size_t instanceIndex)
	{
		static constexpr const char* names[] = { "Learn Source", "Learn Source B", "Learn Source C", "Learn Target" };
		return juce::String(names[static_cast<size_t>(slot)]) +
			(instanceIndex == 0 ? juce::String{} : juce::String(static_cast<int>(instanceIndex + 1)));
	}

	static juce::String getShowParameterID(SpectrumSlot slot, size_t instanceIndex)
	{
		static constexpr const char* names[] = { "A", "B", "C", "T" };
		return juce::String(names[static_cast<size_t>(slot)]) +
			(instanceIndex == 0 ? juce::String{} : juce::String(static_cast<int>(instanceIndex + 1)));
	}

	static juce::String getActionParameterID(const juce::String& name, size_t instanceIndex)
	{
		return name + (instanceIndex == 0 ? juce::String{} : juce::String(static_cast<int>(instanceIndex + 1)));
	}

	using APVTS = juce::AudioProcessorValueTreeState;
	static APVTS::ParameterLayout createParameterLayout(size_t instanceCount = DEFAULT_MATCH_INSTANCES);
	static juce::String getFFTSizeParameterID() { return "FFTSize"; }

private:
	void parameterChanged(const juce::String& parameterID, float newValue) override;
	void handleAsyncUpdate() override;
	void applyFFTSize(int fftSize, bool preserveStoredSpectrums = true);
	const size_t m_numMatchInstances;

public:
	APVTS apvts;

	//==============================================================================
	size_t getNumMatchInstances() const { return m_spectrumMatchFFT.size(); }
	int getNumBins() const { return m_spectrumMatchFFT.front()->getNumBins(); }
	int getFFTSize() const { return m_spectrumMatchFFT.front()->getFFTSize(); }
	bool setManualSpectrumPoints(const std::vector<ManualSpectrumPoint>& points,
		const ManualSpectrumFilterSettings& filterSettings, bool forceUpdate = false);
	bool copyManualSpectrumPoints(std::vector<ManualSpectrumPoint>& points, ManualSpectrumFilterSettings& filterSettings) const;
	unsigned int getManualSpectrumRevision() const noexcept { return m_manualSpectrumRevision.load(std::memory_order_acquire); }
	bool setSharedEQCurvePoints(const std::vector<SharedEQCurvePoint>& points,
		const ManualSpectrumFilterSettings& filterSettings);
	bool copySharedEQCurvePoints(std::vector<SharedEQCurvePoint>& points,
		ManualSpectrumFilterSettings& filterSettings) const;
	unsigned int getSharedEQCurveRevision() const noexcept;
	bool copySummedFilterSpectrum(std::vector<float>& destination) const;
	zazzDSP::SpectrumMatchFFT& getSpectrumMatchFFT(size_t instanceIndex) { return *m_spectrumMatchFFT.at(instanceIndex); }
	const zazzDSP::SpectrumMatchFFT& getSpectrumMatchFFT(size_t instanceIndex) const { return *m_spectrumMatchFFT.at(instanceIndex); }

private:
	bool copySharedEQCurvePointsFromState(std::vector<SharedEQCurvePoint>& points,
		ManualSpectrumFilterSettings& filterSettings) const;
	void storeSharedEQCurvePointsInState(const std::vector<SharedEQCurvePoint>& points,
		const ManualSpectrumFilterSettings& filterSettings);

	std::vector<std::unique_ptr<zazzDSP::SpectrumMatchFFT>> m_spectrumMatchFFT;
	std::atomic<float>* m_fftSizeParameter = nullptr;
	int m_currentFFTSize = zazzDSP::SpectrumMatchFFT::defaultFFTSize;
	juce::SharedResourcePointer<SharedEQCurveResource> m_sharedEQCurve;
	std::vector<float> m_sharedEQRuntime;
	bool m_hasSharedEQ = false;
	bool m_sharedEQRuntimeNeedsUpdate = true;
	unsigned int m_lastSharedEQCurveRevision = 0;

	std::array<std::unique_ptr<SpectrumMatchFFTApply>, N_CHANNELS> m_spectrumApply;

	static constexpr size_t spectrumBinCount = zazzDSP::SpectrumMatchFFT::maximumBinCount;
	static const juce::Identifier manualSpectrumStateID;
	static const juce::Identifier sharedEQCurveStateID;
	std::vector<std::array<juce::AudioParameterBool*, static_cast<size_t>(SpectrumSlot::COUNT)>> m_learnSpectrumButtons;
	std::vector<std::array<std::atomic<float>*, Parameters::COUNT>> m_parameters;
	std::vector<float> m_summedFilterSpectrum;
	std::vector<float> m_manualSpectrumRuntime;
	std::atomic<unsigned int> m_manualSpectrumRevision{ 0 };
	std::array<std::atomic<float>, spectrumBinCount> m_manualSpectrumSnapshot{};
	std::atomic<size_t> m_manualSpectrumSnapshotSize{ 0 };
	std::atomic<unsigned int> m_manualSpectrumSnapshotSequence{ 0 };
	unsigned int m_lastManualSpectrumSnapshotSequence = 0;
	bool m_hasManualSpectrum = false;
	std::array<std::atomic<float>, spectrumBinCount> m_summedFilterSpectrumSnapshot{};
	std::atomic<size_t> m_summedFilterSpectrumSnapshotSize{ 0 };
	std::atomic<unsigned int> m_summedFilterSpectrumSnapshotSequence{ 0 };

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectrumMatchFFTAudioProcessor)
};
