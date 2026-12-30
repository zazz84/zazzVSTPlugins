/*
BEGIN_JUCE_MODULE_DECLARATION

 ID:               zazzGUI
 vendor:           zazz
 version:          1.0.0
 name:             zazzGUI
 description:      Custom gui module
 website:          https://github.com/zazz84
 license:          GPL-3.0 license

 dependencies:     juce_core juce_events juce_gui_basics

END_JUCE_MODULE_DECLARATION
*/

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "classes/Colors.h"
#include "classes/GainReductionMeter.h"
#include "classes/GroupLabel.h"
#include "classes/HorizontalSlider.h"
#include "classes/Panner2D.h"
#include "classes/PluginName.h"
#include "classes/RotarySlider.h"
#include "classes/SpectrogramDisplay.h"
#include "classes/VerticalSlider.h"
#include "classes/TextButton.h"
#include "classes/TextRotarySlide.h"
#include "classes/WaveformDisplay.h"

namespace zazzGUI
{
	static const int PLUGIN_NAME_HEIGHT = 2;
	static const int GROUP_LABEL_HEIGHT = 1;
	static const int ROTARY_SLIDER_HEIGHT = 4;
	static const int SPECTRUM_HEIGHT = 5;
	static const int FOOTER_HEIGHT = 1;
	static const int TAB_HEADER_HEIGHT = 1;
}