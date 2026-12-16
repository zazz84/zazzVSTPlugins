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

#include <array>

#include <JuceHeader.h>

//==============================================================================
class SpatialEQNameAudioProcessor  : public juce::AudioProcessor
                            #if JucePlugin_Enable_ARA
                             , public juce::AudioProcessorARAExtension
                            #endif
{

public:
    //==============================================================================
    SpatialEQNameAudioProcessor();
    ~SpatialEQNameAudioProcessor() override;

	enum Parameters
    {
        LeftRight,
		FrontBack,
        Distance,
        Volume,
        COUNT
    };

    static const int N_CHANNELS = 2;
    static const float MAXIMUM_DISTANCE;
    static const zazzGUI::RotarySlider::ParameterDescription m_parametersDescritpion[];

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
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

	using APVTS = juce::AudioProcessorValueTreeState;
	static APVTS::ParameterLayout createParameterLayout();

	APVTS apvts{ *this, nullptr, "Parameters", createParameterLayout() };

private:	
	//==============================================================================
    float getParameterValue(const Parameters parameter) { return m_parameterValues[static_cast<size_t>(parameter)]; };
    bool loadParameters() noexcept
    {
        bool changed = false;

        for (int i = 0; i < Parameters::COUNT; i++)
        {
            float newValue = m_parameters[i]->load();

            if (fabsf(newValue - m_parameterValues[i]) > 1e-6f)
            {
                m_parameterValues[i] = newValue;
                changed = true;
            }
        }

        return changed;
    }

    void calculateDelays(float& leftDelay, float& rightDelay)
    {
        constexpr float headRadius = 0.0875f;
        constexpr float speedOfSound = 343.0f;

        const float leftRight = juce::jlimit(
            -1.0f, 1.0f, m_parameterValues[Parameters::LeftRight]);

        const float backFront = juce::jlimit(
            -1.0f, 1.0f, m_parameterValues[Parameters::FrontBack]);

        // Angle relative to the front direction.
        const float azimuth = std::atan2(leftRight, backFront);

        // Fold the angle into [-PI/2, PI/2].
        const float theta = std::asin(std::sin(azimuth));

        const float itdSeconds =
            (headRadius / speedOfSound) *
            (std::abs(theta) + std::sin(std::abs(theta)));

        const float itdSamples =
            itdSeconds * static_cast<float>(getSampleRate());

        leftDelay = leftRight > 0.0f ? itdSamples : 0.0f;
        rightDelay = leftRight < 0.0f ? itdSamples : 0.0f;
    }

    //==============================================================================
    std::array<zazzDSP::BiquadFilter, Parameters::COUNT> m_behindListenerFilter;
    std::array<zazzDSP::BiquadFilter, Parameters::COUNT> m_headShaddowFilter;
    std::array<zazzDSP::CircularBuffer, Parameters::COUNT> m_circularBuffer;
    std::array<float, Parameters::COUNT> m_parameterValues;
	std::array<std::atomic<float>*, Parameters::COUNT> m_parameters;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpatialEQNameAudioProcessor)
};
