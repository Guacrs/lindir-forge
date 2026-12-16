// Copyright (c) 2026 Guacrs
// SPDX-License-Identifier: GPL-3.0-or-later

#include "PluginEditor.h"

#include <cmath>

namespace lindirf
{
namespace
{
constexpr float startAngle = juce::MathConstants<float>::pi * 1.25f;
constexpr float endAngle = juce::MathConstants<float>::pi * 2.75f;
constexpr float heatFloorDb = -36.0f;
constexpr float heatCeilingDb = 18.0f;

// Panel geometry in base units (820 x 470).
const juce::Rectangle<float> leftFrame { 16.0f, 70.0f, 242.0f, 384.0f };
const juce::Rectangle<float> windowArea { 272.0f, 70.0f, 292.0f, 236.0f };
const juce::Rectangle<float> stripArea { 272.0f, 316.0f, 292.0f, 84.0f };
const juce::Rectangle<float> rightFrame { 578.0f, 70.0f, 226.0f, 384.0f };
const juce::Point<float> driveCentre { 137.0f, 204.0f };
constexpr float driveRadius = 74.0f;

const char* const styleTips[styleCount] = {
    "Reel: a tape machine's record amplifier. Soft and round, mostly 3rd harmonic, with weight in the lows.",
    "Console: a valve-into-transistor mixing console channel. A forward top end and a mix of 2nd and 3rd.",
    "Germanium: a germanium transistor channel amp. Dense mids, a darker top, mostly 3rd harmonic.",
    "Triode: a triode valve stage. Smooth, with an even-harmonic bloom that grows with level.",
    "Pentode: a pentode valve stage. Thinner lows and a harder, raspier edge."
};

juce::Rectangle<int> scaled(juce::Rectangle<float> area, float s)
{
    return juce::Rectangle<float>(area.getX() * s, area.getY() * s, area.getWidth() * s, area.getHeight() * s).toNearestInt();
}

float curveOutput(const Voicing& v, double u)
{
    return static_cast<float>(Curve::value(v, u + v.bias) - Curve::value(v, v.bias));
}
} // namespace

// ---------------------------------------------------------------------------

void ForgeWindow::setState(Style newStyle, float heatDb, float driveDb) noexcept
{
    if (newStyle != style || std::abs(heatDb - heat) > 0.05f || std::abs(driveDb - drive) > 0.05f)
    {
        style = newStyle;
        heat = heatDb;
        drive = driveDb;
        repaint();
    }
}

void ForgeWindow::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float unit = bounds.getWidth() / 292.0f;
    const float corner = 8.0f * unit;
    const auto& voicing = Voicing::forStyle(style);

    g.setColour(Palette::well);
    g.fillRoundedRectangle(bounds, corner);

    // Coals: a glow from the floor of the window that follows the heat.
    const float warmth = juce::jlimit(0.0f, 1.0f, (heat + 24.0f) / 36.0f);
    if (warmth > 0.0f)
    {
        juce::ColourGradient coals(Palette::ember.withAlpha(0.55f * warmth), bounds.getCentreX(), bounds.getBottom(),
                                   Palette::ember.withAlpha(0.0f), bounds.getCentreX(), bounds.getY() + bounds.getHeight() * 0.35f, false);
        coals.addColour(0.25, Palette::glow.withAlpha(0.18f * warmth));
        g.setGradientFill(coals);
        g.fillRoundedRectangle(bounds, corner);
    }

    const auto plot = bounds.reduced(18.0f * unit, 22.0f * unit).withTrimmedTop(6.0f * unit);
    constexpr float range = 3.0f;    // curve input shown, each side
    constexpr float outRange = 2.2f; // curve output shown, each side
    auto toScreen = [&plot](float u, float y) {
        return juce::Point<float>(plot.getX() + (u / range * 0.5f + 0.5f) * plot.getWidth(),
                                  plot.getCentreY() - y / outRange * 0.5f * plot.getHeight());
    };

    // Grid.
    g.setColour(Palette::hairline.withAlpha(0.6f));
    g.drawLine(plot.getX(), plot.getCentreY(), plot.getRight(), plot.getCentreY(), 1.0f);
    g.drawLine(plot.getCentreX(), plot.getY(), plot.getCentreX(), plot.getBottom(), 1.0f);
    g.setColour(Palette::hairline.withAlpha(0.35f));
    for (float u : { -2.0f, -1.0f, 1.0f, 2.0f })
    {
        const auto top = toScreen(u, outRange);
        g.drawLine(top.x, plot.getY(), top.x, plot.getBottom(), 0.6f);
    }

    // Clean line for reference.
    juce::Path straight;
    straight.startNewSubPath(toScreen(-outRange, -outRange));
    straight.lineTo(toScreen(outRange, outRange));
    const float dashes[] = { 3.0f * unit, 4.0f * unit };
    juce::Path dashed;
    juce::PathStrokeType(1.0f).createDashedStroke(dashed, straight, dashes, 2);
    g.setColour(Palette::dimText.withAlpha(0.35f));
    g.fillPath(dashed);

    // The band of the curve in use now.
    const float span = juce::jlimit(0.0f, range, std::pow(10.0f, heat / 20.0f));
    if (span > 0.01f)
    {
        g.setColour(Palette::ember.withAlpha(0.10f + 0.12f * warmth));
        g.fillRect(juce::Rectangle<float>::leftTopRightBottom(toScreen(-span, 0.0f).x, plot.getY(), toScreen(span, 0.0f).x, plot.getBottom()));
    }

    juce::Path curve, hot;
    constexpr int points = 160;
    bool hotStarted = false;

    for (int i = 0; i <= points; ++i)
    {
        const float u = -range + 2.0f * range * static_cast<float>(i) / points;
        const auto p = toScreen(u, curveOutput(voicing, u));
        if (i == 0)
            curve.startNewSubPath(p);
        else
            curve.lineTo(p);

        if (std::abs(u) <= span)
        {
            if (! hotStarted)
            {
                hot.startNewSubPath(p);
                hotStarted = true;
            }
            else
                hot.lineTo(p);
        }
    }

    g.setColour(Palette::text.withAlpha(0.75f));
    g.strokePath(curve, juce::PathStrokeType(1.6f * unit, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (hotStarted)
    {
        g.setColour(Palette::ember.withAlpha(0.35f));
        g.strokePath(hot, juce::PathStrokeType(6.0f * unit, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(Palette::glow);
        g.strokePath(hot, juce::PathStrokeType(2.2f * unit, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    g.setColour(Palette::dimText);
    g.setFont(juce::Font(10.0f * unit, juce::Font::bold));
    g.drawText("IN", plot.withTrimmedLeft(plot.getWidth() - 20.0f * unit).withTrimmedTop(plot.getHeight() * 0.5f + 2.0f * unit).withHeight(12.0f * unit),
               juce::Justification::centredRight, false);
    g.drawText("OUT", plot.withWidth(40.0f * unit).withX(plot.getCentreX() + 4.0f * unit).withHeight(12.0f * unit),
               juce::Justification::centredLeft, false);

    g.setColour(Palette::text);
    g.setFont(juce::Font(12.0f * unit, juce::Font::bold));
    g.drawText(juce::String(styleNames[static_cast<int>(style)]).toUpperCase(),
               bounds.reduced(12.0f * unit, 8.0f * unit).withHeight(14.0f * unit), juce::Justification::centredLeft, false);
    g.setColour(Palette::dimText);
    g.setFont(juce::Font(10.5f * unit));
    const juce::String heatText = heat > -90.0f ? juce::String(heat, 1) + " dB into the curve" : "No signal";
    g.drawText(heatText, bounds.reduced(12.0f * unit, 8.0f * unit).withHeight(14.0f * unit), juce::Justification::centredRight, false);

    g.setColour(Palette::hairline);
    g.drawRoundedRectangle(bounds.reduced(0.5f), corner, 1.0f);
}

void HarmonicStrip::setState(Style style, float heatDb)
{
    std::array<float, 7> next {};
    next.fill(-120.0f);

    if (heatDb > -60.0f)
        next = Curve::harmonicsDb(Voicing::forStyle(style), std::pow(10.0, heatDb / 20.0));

    bool changed = false;
    for (size_t i = 0; i < next.size(); ++i)
        changed = changed || std::abs(next[i] - levels[i]) > 0.1f;

    if (changed)
    {
        levels = next;
        repaint();
    }
}

void HarmonicStrip::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float unit = bounds.getWidth() / 292.0f;
    g.setColour(Palette::well);
    g.fillRoundedRectangle(bounds, 8.0f * unit);

    auto area = bounds.reduced(14.0f * unit, 10.0f * unit);
    const auto labels = area.removeFromBottom(14.0f * unit);
    const float slot = area.getWidth() / 7.0f;
    constexpr float floorDb = -60.0f;

    for (int i = 0; i < 7; ++i)
    {
        const float fill = juce::jlimit(0.0f, 1.0f, (levels[static_cast<size_t>(i)] - floorDb) / -floorDb);
        auto bar = juce::Rectangle<float>(area.getX() + slot * i + slot * 0.22f, area.getY(), slot * 0.56f, area.getHeight());
        g.setColour(Palette::ash.withAlpha(0.35f));
        g.fillRoundedRectangle(bar, 2.0f * unit);

        const auto lit = bar.withTrimmedTop(bar.getHeight() * (1.0f - fill));
        const bool even = (i % 2) == 0; // harmonic 2, 4, 6, 8
        g.setColour((even ? Palette::glow : Palette::ember).withAlpha(0.9f));
        g.fillRoundedRectangle(lit, 2.0f * unit);

        g.setColour(Palette::dimText);
        g.setFont(juce::Font(10.0f * unit, juce::Font::bold));
        g.drawText(juce::String(i + 2), juce::Rectangle<float>(area.getX() + slot * i, labels.getY(), slot, labels.getHeight()),
                   juce::Justification::centred, false);
    }

    g.setColour(Palette::hairline);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 8.0f * unit, 1.0f);
}

// ---------------------------------------------------------------------------

PluginEditor::PluginEditor(LindirForgeAudioProcessor& owner)
    : AudioProcessorEditor(owner), processor(owner)
{
    setLookAndFeel(&look);
    auto& apvts = processor.getState().apvts;

    addKnob(ParameterIDs::drive, "DRIVE", driveCentre, driveRadius,
            "Gain into the curve, 0 to 36 dB. The ring shows how hard the signal is hitting it.");
    addToggle(ParameterIDs::punish, "PUNISH", { 87.0f, 330.0f, 100.0f, 34.0f }, "Another 20 dB of drive.");

    addKnob(ParameterIDs::lowCut, "LOW CUT", { 636.0f, 128.0f }, 30.0f,
            "High-pass before the curve, 12 dB per octave. All the way down is Off.");
    addToggle(ParameterIDs::thump, "THUMP", { 604.0f, 176.0f, 64.0f, 22.0f },
              "A resonant bump of about 4 dB at the Low Cut frequency. Needs Low Cut on.");
    addKnob(ParameterIDs::highCut, "HIGH CUT", { 748.0f, 128.0f }, 30.0f,
            "Low-pass after the curve. All the way up is Off.");
    addToggle(ParameterIDs::steep, "STEEP", { 716.0f, 176.0f, 64.0f, 22.0f },
              "High Cut slope: 6 dB per octave off, 30 dB per octave on.");
    addKnob(ParameterIDs::tone, "TONE", { 636.0f, 262.0f }, 30.0f,
            "Dark to bright tilt around 800 Hz before the curve, up to 6 dB at each end.", true);
    addKnob(ParameterIDs::mix, "MIX", { 748.0f, 262.0f }, 30.0f,
            "Blend of the dry input and the forged signal. The dry path is delayed to the sample, so blends do not comb.");
    addKnob(ParameterIDs::output, "OUTPUT", { 636.0f, 392.0f }, 30.0f, "Level after the mix.", true);
    addToggle(ParameterIDs::autoGain, "AUTO", { 716.0f, 376.0f, 64.0f, 28.0f },
              "Turns the forged signal down as Drive goes up, so a typical level is loudest near the middle of the knob.");

    for (int i = 0; i < styleCount; ++i)
    {
        auto button = std::make_unique<juce::TextButton>(juce::String(styleNames[i]).toUpperCase());
        button->setTooltip(styleTips[i]);
        button->onClick = [this, i] {
            if (styleAttachment != nullptr)
                styleAttachment->setValueAsCompleteGesture(static_cast<float>(i));
        };
        addAndMakeVisible(*button);
        styleButtons[static_cast<size_t>(i)] = std::move(button);
    }

    styleAttachment = std::make_unique<juce::ParameterAttachment>(
        *apvts.getParameter(ParameterIDs::style), [this](float value) {
            styleIndex = juce::jlimit(0, styleCount - 1, juce::roundToInt(value));
            updateStyleButtons();
        });
    styleAttachment->sendInitialUpdate();

    for (int i = 0; i < qualityCount; ++i)
    {
        auto button = std::make_unique<juce::TextButton>(qualityNames[i]);
        button->setTooltip("Oversampling. 2x is light on the processor, 8x is the cleanest top end. The latency stays the same.");
        button->onClick = [this, i] {
            if (qualityAttachment != nullptr)
                qualityAttachment->setValueAsCompleteGesture(static_cast<float>(i));
        };
        addAndMakeVisible(*button);
        qualityButtons[static_cast<size_t>(i)] = std::move(button);
    }

    qualityAttachment = std::make_unique<juce::ParameterAttachment>(
        *apvts.getParameter(ParameterIDs::quality), [this](float value) {
            qualityIndex = juce::jlimit(0, qualityCount - 1, juce::roundToInt(value));
            updateQualityButtons();
        });
    qualityAttachment->sendInitialUpdate();

    inButton.setTooltip("Forge in. Off passes the input through, still delayed to match.");
    inButton.setClickingTogglesState(true);
    addAndMakeVisible(inButton);
    bypassAttachment = std::make_unique<juce::ParameterAttachment>(
        *apvts.getParameter(ParameterIDs::bypass),
        [this](float value) { inButton.setToggleState(value < 0.5f, juce::dontSendNotification); });
    inButton.onClick = [this] { bypassAttachment->setValueAsCompleteGesture(inButton.getToggleState() ? 0.0f : 1.0f); };
    bypassAttachment->sendInitialUpdate();

    addAndMakeVisible(window);
    addAndMakeVisible(harmonics);
    window.setInterceptsMouseClicks(false, false);
    harmonics.setTooltip("Harmonics 2 to 8 for the level going into the curve, against the fundamental. Even ones glow brighter.");

    // Read the saved width first: setting the limits resizes the editor, and
    // resized() writes the width back to the session.
    const auto& session = apvts.state;
    const int savedWidth = juce::jlimit(baseWidth * 3 / 4, baseWidth * 2,
                                        static_cast<int>(session.getProperty("editorWidth", baseWidth)));

    setResizable(true, true);
    setResizeLimits(baseWidth * 3 / 4, baseHeight * 3 / 4, baseWidth * 2, baseHeight * 2);

    if (auto* limits = getConstrainer())
        limits->setFixedAspectRatio(static_cast<double>(baseWidth) / static_cast<double>(baseHeight));

    sizeReady = true;
    setSize(savedWidth, juce::roundToInt(savedWidth * static_cast<double>(baseHeight) / baseWidth));
    refreshMeters(true);
    startTimerHz(frameRate);
}

PluginEditor::~PluginEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void PluginEditor::addKnob(const char* parameterId, const juce::String& caption, juce::Point<float> centre, float radius,
                           const juce::String& tooltip, bool bipolar)
{
    Knob knob;
    knob.parameterId = parameterId;
    knob.caption = caption;
    knob.centre = centre;
    knob.radius = radius;
    knob.slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
    knob.slider->setRotaryParameters(startAngle, endAngle, true);
    knob.slider->setTooltip(tooltip);
    knob.slider->setPopupDisplayEnabled(true, true, this);
    knob.slider->getProperties().set(ForgeLook::bipolarProperty, bipolar);
    knob.slider->onValueChange = [this] { repaint(); };
    addAndMakeVisible(*knob.slider);
    knob.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processor.getState().apvts, parameterId, *knob.slider);
    knobs.push_back(std::move(knob));
}

void PluginEditor::addToggle(const char* parameterId, const juce::String& text, juce::Rectangle<float> area,
                             const juce::String& tooltip)
{
    Toggle toggle;
    toggle.parameterId = parameterId;
    toggle.area = area;
    toggle.button = std::make_unique<juce::TextButton>(text);
    toggle.button->setClickingTogglesState(true);
    toggle.button->setTooltip(tooltip);
    addAndMakeVisible(*toggle.button);
    toggle.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor.getState().apvts, parameterId, *toggle.button);
    toggles.push_back(std::move(toggle));
}

juce::Slider* PluginEditor::findKnob(const juce::String& parameterId) noexcept
{
    for (auto& knob : knobs)
        if (knob.parameterId == parameterId)
            return knob.slider.get();
    return nullptr;
}

juce::Button* PluginEditor::findButton(const juce::String& name) noexcept
{
    for (auto& toggle : toggles)
        if (toggle.parameterId == name || toggle.button->getButtonText() == name)
            return toggle.button.get();
    for (auto& button : styleButtons)
        if (button->getButtonText().equalsIgnoreCase(name))
            return button.get();
    for (auto& button : qualityButtons)
        if (button->getButtonText() == name)
            return button.get();
    return name == "IN" ? &inButton : nullptr;
}

void PluginEditor::updateStyleButtons()
{
    for (int i = 0; i < styleCount; ++i)
        styleButtons[static_cast<size_t>(i)]->setToggleState(i == styleIndex, juce::dontSendNotification);
    repaint();
}

void PluginEditor::updateQualityButtons()
{
    for (int i = 0; i < qualityCount; ++i)
        qualityButtons[static_cast<size_t>(i)]->setToggleState(i == qualityIndex, juce::dontSendNotification);
}

void PluginEditor::refreshMeters(bool snap)
{
    const float heat = processor.getEngine().takeHeatDb();
    const float release = 14.0f / frameRate; // dB per frame

    if (snap || heat >= displayedHeat)
        displayedHeat = heat;
    else
        displayedHeat = std::max(heat, displayedHeat - release);

    if (displayedHeat < -90.0f)
        displayedHeat = -100.0f;

    const auto& state = processor.getState();
    const auto style = static_cast<Style>(styleIndex);
    window.setState(style, displayedHeat, ForgeEngine::driveGainDb(state.getDrive(), state.isPunish()));
    harmonics.setState(style, displayedHeat);
    repaint(scaled(leftFrame, scale()));
}

void PluginEditor::timerCallback()
{
    refreshMeters(false);
}

void PluginEditor::resized()
{
    const float s = scale();

    if (sizeReady)
        processor.getState().apvts.state.setProperty("editorWidth", getWidth(), nullptr);

    for (auto& knob : knobs)
    {
        const float r = knob.radius;
        knob.slider->setBounds(scaled({ knob.centre.x - r, knob.centre.y - r, r * 2.0f, r * 2.0f }, s));
    }

    for (auto& toggle : toggles)
        toggle.button->setBounds(scaled(toggle.area, s));

    for (int i = 0; i < styleCount; ++i)
        styleButtons[static_cast<size_t>(i)]->setBounds(scaled({ 300.0f + 88.0f * i, 16.0f, 82.0f, 30.0f }, s));

    for (int i = 0; i < qualityCount; ++i)
        qualityButtons[static_cast<size_t>(i)]->setBounds(scaled({ 272.0f + 46.0f * i, 414.0f, 40.0f, 24.0f }, s));

    inButton.setBounds(scaled({ 756.0f, 16.0f, 48.0f, 30.0f }, s));
    window.setBounds(scaled(windowArea, s));
    harmonics.setBounds(scaled(stripArea, s));
}

void PluginEditor::paintKnobCaption(juce::Graphics& g, const Knob& knob) const
{
    const float r = knob.radius;
    g.setColour(Palette::dimText);
    g.setFont(juce::Font(r > 40.0f ? 14.0f : 10.5f, juce::Font::bold));
    g.drawText(knob.caption, juce::Rectangle<float>(knob.centre.x - 60.0f, knob.centre.y - r - (r > 40.0f ? 44.0f : 17.0f), 120.0f, 14.0f),
               juce::Justification::centred, false);

    g.setColour(Palette::text);
    g.setFont(juce::Font(r > 40.0f ? 15.0f : 11.0f));
    const auto text = knob.slider->getTextFromValue(knob.slider->getValue());
    g.drawText(text, juce::Rectangle<float>(knob.centre.x - 60.0f, knob.centre.y + r + (r > 40.0f ? 26.0f : 1.0f), 120.0f, 14.0f),
               juce::Justification::centred, false);
}

void PluginEditor::paintHeatRing(juce::Graphics& g) const
{
    const float ringRadius = driveRadius + 14.0f;
    juce::Path track;
    track.addCentredArc(driveCentre.x, driveCentre.y, ringRadius, ringRadius, 0.0f, startAngle, endAngle, true);
    g.setColour(Palette::ash.withAlpha(0.35f));
    g.strokePath(track, juce::PathStrokeType(5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float position = juce::jlimit(0.0f, 1.0f, (displayedHeat - heatFloorDb) / (heatCeilingDb - heatFloorDb));
    if (position > 0.0f)
    {
        const float angle = startAngle + position * (endAngle - startAngle);
        juce::Path lit;
        lit.addCentredArc(driveCentre.x, driveCentre.y, ringRadius, ringRadius, 0.0f, startAngle, angle, true);
        g.setColour(Palette::ember.withAlpha(0.3f));
        g.strokePath(lit, juce::PathStrokeType(11.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(position > 0.67f ? Palette::glow : Palette::ember);
        g.strokePath(lit, juce::PathStrokeType(5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // The knee: 0 dB into the curve.
    const float kneeAngle = startAngle + (0.0f - heatFloorDb) / (heatCeilingDb - heatFloorDb) * (endAngle - startAngle);
    g.setColour(Palette::text.withAlpha(0.7f));
    g.drawLine({ driveCentre.getPointOnCircumference(ringRadius - 7.0f, kneeAngle),
                 driveCentre.getPointOnCircumference(ringRadius + 7.0f, kneeAngle) }, 1.5f);
}

void PluginEditor::paint(juce::Graphics& g)
{
    const float s = scale();
    g.fillAll(Palette::background);
    g.addTransform(juce::AffineTransform::scale(s));

    const auto base = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(baseWidth), static_cast<float>(baseHeight));
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff1c1c1f), 0.0f, 0.0f, juce::Colour(0xff111112), 0.0f, base.getBottom(), false));
    g.fillRect(base);

    // Wordmark.
    g.setColour(Palette::dimText);
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.drawText("L I N D I R", juce::Rectangle<float>(24.0f, 12.0f, 120.0f, 14.0f), juce::Justification::centredLeft, false);
    g.setColour(Palette::text);
    g.setFont(juce::Font(26.0f, juce::Font::bold));
    g.drawText("FORGE", juce::Rectangle<float>(22.0f, 24.0f, 140.0f, 28.0f), juce::Justification::centredLeft, false);
    g.setColour(Palette::ember);
    g.fillEllipse(juce::Rectangle<float>(7.0f, 7.0f).withCentre({ 117.0f, 41.0f }));

    for (auto frame : { leftFrame, rightFrame })
    {
        g.setColour(Palette::panel);
        g.fillRoundedRectangle(frame, 10.0f);
        g.setColour(Palette::hairline);
        g.drawRoundedRectangle(frame.reduced(0.5f), 10.0f, 1.0f);
    }

    paintHeatRing(g);

    for (const auto& knob : knobs)
        paintKnobCaption(g, knob);

    g.setColour(Palette::dimText);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("OVERSAMPLING", juce::Rectangle<float>(414.0f, 414.0f, 150.0f, 24.0f), juce::Justification::centredRight, false);
    g.drawText("HEAT", juce::Rectangle<float>(driveCentre.x - 40.0f, 394.0f, 80.0f, 14.0f), juce::Justification::centred, false);
    g.setColour(Palette::text);
    g.setFont(juce::Font(12.0f));
    g.drawText(displayedHeat > -90.0f ? juce::String(displayedHeat, 1) + " dB" : juce::String("-"),
               juce::Rectangle<float>(driveCentre.x - 40.0f, 410.0f, 80.0f, 16.0f), juce::Justification::centred, false);
}

void PluginEditor::paintOverChildren(juce::Graphics&) {}

} // namespace lindirf
