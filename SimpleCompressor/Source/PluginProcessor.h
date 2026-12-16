#pragma once

#include <cmath>
#include <array>

#include <JuceHeader.h>

//==============================================================================
class SimpleCompressorAudioProcessor  : public juce::AudioProcessor
                            #if JucePlugin_Enable_ARA
                             , public juce::AudioProcessorARAExtension
                            #endif
{

public:
    //==============================================================================
    SimpleCompressorAudioProcessor();
    ~SimpleCompressorAudioProcessor() override;

    enum Parameters
    {
        Threshold,
        Attack,
        Release,
        Volume,
        COUNT
    };
    
    static const int N_CHANNELS = 8;
    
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

    float getGainReduction()
    {
        const float gainReduction = juce::Decibels::gainToDecibels(m_compressionMultiplier);
        m_compressionMultiplier = 1.0f;
        return fabsf(gainReduction);
    }

    void isEditorOpen(bool isOpen) { m_editorIsOpen.store(isOpen); }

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

    //==============================================================================

	zazzDSP::SimpleCompressor m_compressor[N_CHANNELS];

    std::array<float, Parameters::COUNT> m_parameterValues;
    std::array<std::atomic<float>*, Parameters::COUNT> m_parameters;
	float m_compressionMultiplier = 1.0f;
    std::atomic<bool> m_editorIsOpen { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleCompressorAudioProcessor)
};
