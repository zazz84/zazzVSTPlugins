#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace zazzDSP
{
    class FileIO
    {
    public:
        /**
            Opens an asynchronous save chooser and writes the supplied values as a JSON numeric array.
            The suggested filename is placed in the user's Documents folder and receives a .json
            extension if the chosen path has none. Cancelling leaves the file unchanged; write failures
            are reported in an alert. The chooser must remain alive until its callback completes.
        */
        static void saveFloatArrayAsJson(
            const std::vector<float>& values,
            const juce::String& suggestedFileName,
            std::unique_ptr<juce::FileChooser>& chooser)
        {
            juce::Array<juce::var> jsonValues;
            for (const auto value : values)
            {
                jsonValues.add(static_cast<double>(value));
            }

            const auto jsonText = juce::JSON::toString(juce::var(jsonValues), true);
            const auto suggestedFile = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                .getChildFile(suggestedFileName + ".json");

            chooser = std::make_unique<juce::FileChooser>(
                "Save spectrum as JSON...",
                suggestedFile,
                "*.json");

            chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                [jsonText](const juce::FileChooser& fileChooser)
                {
                    auto file = fileChooser.getResult();
                    if (file == juce::File{})
                    {
                        return;
                    }

                    if (file.getFileExtension().isEmpty())
                    {
                        file = file.withFileExtension(".json");
                    }

                    if (!file.replaceWithText(jsonText))
                    {
                        showFileError("Could not save spectrum file:\n" + file.getFullPathName());
                    }
                });
        }

        /**
            Opens an asynchronous chooser for a JSON file containing a single numeric array, for example
            [0.1, 0.25, 0.5]. Values must be finite and convertible to float. When expectedArraySize is
            positive, non-empty arrays must have exactly that many elements; empty arrays are accepted
            to represent a cleared spectrum. onLoaded is called only after the entire file validates,
            and receives ownership of the parsed values. Cancelling or invalid input does not call it.
            The chooser must remain alive until its callback completes.
        */
        static void loadFloatArrayFromJson(
            std::unique_ptr<juce::FileChooser>& chooser,
            std::function<void(std::vector<float>)> onLoaded,
            int expectedArraySize = 0)
        {
            chooser = std::make_unique<juce::FileChooser>(
                "Load spectrum JSON...",
                juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
                "*.json");

            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [onLoaded = std::move(onLoaded), expectedArraySize](const juce::FileChooser& fileChooser)
                {
                    const auto file = fileChooser.getResult();
                    if (file == juce::File{})
                    {
                        return;
                    }

                    const auto parsedJson = juce::JSON::parse(file);
                    if (!parsedJson.isArray())
                    {
                        showFileError("The selected file does not contain a JSON array:\n" + file.getFullPathName());
                        return;
                    }

                    std::vector<float> values;
                    const auto* jsonValues = parsedJson.getArray();
                    if (expectedArraySize > 0 && !jsonValues->isEmpty() && jsonValues->size() != expectedArraySize)
                    {
                        showFileError("The selected spectrum file has an unexpected number of bins:\n" + file.getFullPathName());
                        return;
                    }

                    values.reserve(static_cast<size_t>(jsonValues->size()));
                    for (const auto& value : *jsonValues)
                    {
                        if (!value.isInt() && !value.isInt64() && !value.isDouble())
                        {
                            showFileError("The selected spectrum file contains a non-numeric value:\n" + file.getFullPathName());
                            return;
                        }

                        const auto floatValue = static_cast<float>(static_cast<double>(value));
                        if (!std::isfinite(floatValue))
                        {
                            showFileError("The selected spectrum file contains an invalid value:\n" + file.getFullPathName());
                            return;
                        }

                        values.push_back(floatValue);
                    }

                    if (onLoaded)
                    {
                        onLoaded(std::move(values));
                    }
                });
        }

        static void openWavFile(
            juce::AudioBuffer<float>& buffer,
            int& sampleRate,
            juce::AudioFormatManager& formatManager,
            juce::String& fileFullPathName,
            std::unique_ptr<juce::FileChooser>& chooser,
            std::function<void()> onLoaded = nullptr)
        {
            chooser = std::make_unique<juce::FileChooser>(
                "Select a Wave file ...",
                juce::File{},
                "*.wav");

            auto chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;

            chooser->launchAsync(chooserFlags, [&buffer, &sampleRate, &formatManager, &fileFullPathName, onLoaded](const juce::FileChooser& fc)
            {
                auto file = fc.getResult();

                if (file != juce::File{})
                {
                    // Set file name
                    fileFullPathName = file.getFullPathName();

                    auto* reader = formatManager.createReaderFor(file);

                    if (reader != nullptr)
                    {
                        const int samples = (int)reader->lengthInSamples;

                        if (samples != 0)
                        {
                            // Set sample rate
                            sampleRate = static_cast<int>(reader->sampleRate);

                            // Create audio buffer
                            buffer.setSize((int)reader->numChannels, (int)reader->lengthInSamples);
                            reader->read(&buffer, 0, (int)reader->lengthInSamples, 0, true, true);

                            // Callback when file is loaded
                            if (onLoaded)
                            {
                                juce::MessageManager::callAsync(onLoaded);
                            }
                        }
                    }
                }
            });
        }

        //==========================================================================
        static void saveWavFile(
            juce::AudioBuffer<float>& buffer,
            int sampleRate,
            std::unique_ptr<juce::FileChooser>& chooser,
            int bitDepth = 32,
            std::function<void(const juce::File&)> onSaveComplete = nullptr,
            bool showNotification = true)
        {
            chooser = std::make_unique<juce::FileChooser>(
                "Save processed Wav file as...",
                juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
                "*.wav");

            int flag = juce::FileBrowserComponent::saveMode;

            chooser->launchAsync(flag, [&buffer, sampleRate, bitDepth, onSaveComplete, showNotification](const juce::FileChooser& fc)
            {
                juce::File outFile = fc.getResult();
                if (outFile == juce::File())
                    return;

                if (outFile.getFileExtension().isEmpty())
                    outFile = outFile.withFileExtension(".wav");

                // Save on background thread
                std::thread([outFile, &buffer, sampleRate, bitDepth, onSaveComplete, showNotification]()
                {
                    juce::WavAudioFormat wavFormat;
                    std::unique_ptr<juce::FileOutputStream> stream(outFile.createOutputStream());

                    bool ok = false;
                    if (stream != nullptr)
                    {
                        std::unique_ptr<juce::AudioFormatWriter> writer(
                            wavFormat.createWriterFor(stream.get(), sampleRate, buffer.getNumChannels(), bitDepth, {}, 0));

                        if (writer != nullptr)
                        {
                            stream.release(); // writer owns stream
                            ok = writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples());
                        }
                    }

                    // Notify on UI thread
                    juce::MessageManager::callAsync([outFile, ok, onSaveComplete, showNotification]()
                    {
                        if (ok)
                        {
                            if (showNotification)
                            {
                                juce::AlertWindow::showMessageBoxAsync(
                                    juce::AlertWindow::InfoIcon,
                                    "Saved",
                                    "Processed file saved to:\n" + outFile.getFullPathName());
                            }

                            // Call the completion callback
                            if (onSaveComplete)
                            {
                                onSaveComplete(outFile);
                            }
                        }
                        else
                            juce::AlertWindow::showMessageBoxAsync(
                                juce::AlertWindow::WarningIcon,
                                "Error",
                                "Failed to save file!");
                    });
                }).detach();
            });
        }

    private:
        static void showFileError(const juce::String& message)
        {
            juce::AlertWindow::showMessageBoxAsync(
                juce::AlertWindow::WarningIcon,
                "File Error",
                message);
        }

        FileIO() = default;
    };

} // namespace zazzDSP
