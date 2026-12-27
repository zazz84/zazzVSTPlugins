/*
BEGIN_JUCE_MODULE_DECLARATION

 ID:               zazzDSP
 vendor:           zazz
 version:          1.0.0
 name:             zazzDSP
 description:      Custom DSP module
 website:          https://github.com/zazz84
 license:          GPL-3.0 license

 dependencies:     juce_core juce_events juce_gui_basics

END_JUCE_MODULE_DECLARATION
*/

#pragma once

#include "Filters/BiquadFilter.h"
#include "Filters/SpectrumMatchFFT.h"


#include "Utilities/CircularBuffer.h"
#include "Utilities/FileIO.h"
#include "Utilities/Spectrum.h"
#include "Utilities/Statistics.h"

#include "Dynamics/EnvelopeFollower.h"
#include "Dynamics/SimpleCompressor.h"

namespace zazzDSP
{
	static constexpr float PI = 3.14159265358979323846f;
    static constexpr float PI_HALF = PI / 2.0f;
    static constexpr float TWO_PI = 2.0f * PI;
}