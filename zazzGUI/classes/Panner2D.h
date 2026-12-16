#pragma once

#include <JuceHeader.h>

#include "Colors.h"

namespace zazzGUI
{

    class Panner2DComponent : public juce::Component
    {
    public:
        Panner2DComponent()
        {
            setMouseCursor(juce::MouseCursor::CrosshairCursor);
        }

        void setPosition(float newLeftRight, float newFrontBack)
        {
            leftRight = juce::jlimit(-1.0f, 1.0f, newLeftRight);
            frontBack = juce::jlimit(-1.0f, 1.0f, newFrontBack);
            repaint();
        }

        void setDistance(float newDistance)
        {
            const float currentDistance = std::sqrt(leftRight * leftRight + frontBack * frontBack);

            if (currentDistance > 0.0001f)
            {
                const float scale = newDistance / currentDistance;
                leftRight *= scale;
                frontBack *= scale;
            }
            else
            {
                // If emitter is in the center, pick a default direction
                leftRight = newDistance;
                frontBack = 0.0f;
            }

            leftRight = juce::jlimit(-1.0f, 1.0f, leftRight);
            frontBack = juce::jlimit(-1.0f, 1.0f, frontBack);

            repaint();

            if (onPositionChanged)
                onPositionChanged(leftRight, frontBack);
        }

        float getDistance() const
        {
            return std::sqrt(leftRight * leftRight + frontBack * frontBack);
        }

        float getLeftRight() const { return leftRight; }
        float getFrontBack() const { return frontBack; }

        std::function<void(float, float)> onPositionChanged;

        void paint(juce::Graphics& g) override
        {
            auto bounds = getLocalBounds().toFloat().reduced(10.0f);
            auto side = juce::jmin(bounds.getWidth(), bounds.getHeight());
            auto square = juce::Rectangle<float>(bounds.getCentreX() - side * 0.5f,
                                                 bounds.getCentreY() - side * 0.5f,
                                                 side, side);

            g.setColour(juce::Colours::darkgrey);
            g.fillRect(square);

            g.setColour(juce::Colours::grey);
            g.drawRect(square, 2.0f);

            // Axis lines
            g.setColour(juce::Colours::dimgrey);
            g.drawLine(square.getX(), square.getCentreY(), square.getRight(), square.getCentreY(), 1.0f);
            g.drawLine(square.getCentreX(), square.getY(), square.getCentreX(), square.getBottom(), 1.0f);

            // Listener (center)
            auto listenerPos = square.getCentre();
            g.setColour(juce::Colours::white);
            g.fillEllipse(listenerPos.x - 5.0f, listenerPos.y - 5.0f, 10.0f, 10.0f);

            g.setColour(juce::Colours::black);
            g.drawEllipse(listenerPos.x - 5.0f, listenerPos.y - 5.0f, 10.0f, 10.0f, 1.5f);

            // Emitter
            auto emitterPos = positionToPoint(square, leftRight, frontBack);
            g.setColour(juce::Colours::orange);
            g.fillEllipse(emitterPos.x - 7.0f, emitterPos.y - 7.0f, 14.0f, 14.0f);

            g.setColour(juce::Colours::black);
            g.drawEllipse(emitterPos.x - 7.0f, emitterPos.y - 7.0f, 14.0f, 14.0f, 1.5f);
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            updateFromMouse(e.position);
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            updateFromMouse(e.position);
        }

    private:
        float leftRight = 0.0f; // -1 left, +1 right
        float frontBack  = 0.0f; // -1 back/front? (see mapping below)

        static juce::Point<float> positionToPoint(const juce::Rectangle<float>& square,
                                                  float lr, float fb)
        {
            // X: left(-1) to right(+1)
            // Y: front/back mapped top/bottom
            float x = juce::jmap(lr, -1.0f, 1.0f, square.getX(), square.getRight());
            float y = juce::jmap(fb,  1.0f, -1.0f, square.getY(), square.getBottom());
            return { x, y };
        }

        static juce::Point<float> pointToPosition(const juce::Rectangle<float>& square,
                                                  juce::Point<float> p)
        {
            float lr = juce::jmap(p.x, square.getX(), square.getRight(), -1.0f, 1.0f);
            float fb = juce::jmap(p.y, square.getY(), square.getBottom(), 1.0f, -1.0f);
            return { lr, fb };
        }

        void updateFromMouse(juce::Point<float> mousePos)
        {
            auto bounds = getLocalBounds().toFloat().reduced(10.0f);
            auto side = juce::jmin(bounds.getWidth(), bounds.getHeight());
            auto square = juce::Rectangle<float>(bounds.getCentreX() - side * 0.5f,
                                                 bounds.getCentreY() - side * 0.5f,
                                                 side, side);

            auto pos = pointToPosition(square, mousePos);

            leftRight = juce::jlimit(-1.0f, 1.0f, pos.x);
            frontBack  = juce::jlimit(-1.0f, 1.0f, pos.y);

            repaint();

            if (onPositionChanged)
                onPositionChanged(leftRight, frontBack);
        }
    };
}