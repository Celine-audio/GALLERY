#include "RoutingSelector.h"

#include "Lean.h"

#include <CelineUI/Theme.h>

using namespace Celine;

namespace
{
    /** Between two choices: LEAN's cell, so the three read as one row of fields. */
    constexpr int gap = Ui::Space::cell;

    /** A row tall, as every field on the page is. */
    constexpr int buttonHeight = Ui::Space::row;

    /** Wide enough for a line of four dots to read as four, rather than as a dashed
        line, at the size the window opens at. */
    constexpr int buttonWidth = 46;

    const char* describe (Parameters::Routing routing)
    {
        switch (routing)
        {
            case Parameters::Routing::twoChains:
                return "Two chains: 1 into 2, beside 3 into 4. The pad blends the two, top to bottom.";

            case Parameters::Routing::series:
                return "Series: 1 into 2 into 3 into 4. One path, so nothing to blend.";

            case Parameters::Routing::parallel:
                break;
        }

        return "Parallel: each cabinet hears the input, and the pad blends all four.";
    }
}

//==============================================================================
class RoutingSelector::Choice : public juce::Button
{
public:
    explicit Choice (Parameters::Routing routingToDraw)
        : juce::Button (Parameters::routingNames[(size_t) routingToDraw]), routing (routingToDraw)
    {
        setTooltip (describe (routing));
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto on = getToggleState();

        // A field like every choice on the page, its rule the accent while it is the
        // wiring in force. Not filled with the accent, as a segment is: four cabinet
        // colours on a full accent ground lose whichever is nearest it, which is the one
        // thing a picture made of colours cannot afford.
        Ui::drawField (g, bounds, highlighted, on);

        // Faded rather than greyed when not chosen: the colours are what tell the three
        // apart, so they stay -- only quieter than the one in force.
        drawWiring (g, routing, bounds.reduced (7.0f, 5.0f), on || highlighted ? 1.0f : 0.5f);

        juce::ignoreUnused (down);
    }

    const Parameters::Routing routing;
};

//==============================================================================
RoutingSelector::RoutingSelector (juce::RangedAudioParameter& routingParameter)
{
    for (size_t index = 0; index < choices.size(); ++index)
    {
        const auto routing = (Parameters::Routing) index;
        auto choice = std::make_unique<Choice> (routing);

        choice->onClick = [this, routing]
        {
            if (attachment != nullptr)
                attachment->setValueAsCompleteGesture ((float) routing);
        };

        addAndMakeVisible (*choice);
        choices[index] = std::move (choice);
    }

    attachment = std::make_unique<juce::ParameterAttachment> (
        routingParameter,
        [this] (float value) { select (Parameters::routingForChoice (juce::roundToInt (value))); });

    attachment->sendInitialUpdate();
}

RoutingSelector::~RoutingSelector() = default;

void RoutingSelector::select (Parameters::Routing routing)
{
    current = routing;

    for (auto& choice : choices)
        choice->setToggleState (choice->routing == routing, juce::dontSendNotification);

    if (onChanged != nullptr)
        onChanged (routing);
}

//==============================================================================
void RoutingSelector::drawWiring (juce::Graphics& g, Parameters::Routing routing,
                                  juce::Rectangle<float> area, float alpha)
{
    // One line per chain, and a dot on it per cabinet, left to right in the order the
    // signal reaches them. Rows are what is in parallel; along a row is what is in
    // series. That is the whole grammar, and all three pictures are written in it.
    const auto chains = routing == Parameters::Routing::series    ? 1
                      : routing == Parameters::Routing::twoChains ? 2
                                                                  : ParamID::numSlots;
    const auto perChain = ParamID::numSlots / chains;

    const auto rowHeight = area.getHeight() / (float) chains;
    const auto spacing = area.getWidth() / (float) perChain;

    // As big as the tightest direction allows and no bigger: four dots along a line
    // that touch read as one bar, and four lines whose dots touch read as one column.
    const auto radius = juce::jmin (2.5f, rowHeight * 0.42f, spacing * 0.3f);

    for (int chain = 0; chain < chains; ++chain)
    {
        const auto y = area.getY() + rowHeight * ((float) chain + 0.5f);

        g.setColour (Theme::phLabel().withMultipliedAlpha (alpha));
        g.drawLine (area.getX(), y, area.getRight(), y, 1.0f);

        for (int step = 0; step < perChain; ++step)
        {
            const auto slot = chain * perChain + step;
            const auto x = area.getX() + area.getWidth() * ((float) step + 0.5f) / (float) perChain;

            g.setColour (Theme::irSlot (slot).withMultipliedAlpha (alpha));
            g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre ({ x, y }));
        }
    }
}

//==============================================================================
void RoutingSelector::paint (juce::Graphics& g)
{
    // The blend's heading: its name over a rule, as every section on the page is headed,
    // with the wiring on the same line. The pad hangs from the rule, and the two are one
    // section: how the cabinets are wired, then how much of each wiring is heard.
    const auto band = getLocalBounds().toFloat();

    Ui::textOnCaps (g, "BLEND", band.withTrimmedBottom (Ui::Space::cell), Ui::spaced (Ui::heavy (11.0f), 2.0f),
                    Theme::phInk());

    g.setColour (Theme::phRule());
    g.fillRect (band.withTop (band.getBottom() - 1.0f));
}

void RoutingSelector::resized()
{
    // Right to left, so the three keep their pitch whatever the column's width, standing
    // on the rule's line a cell above it.
    auto row = getLocalBounds().withTrimmedBottom (Ui::Space::cell);
    row = row.withSizeKeepingCentre (row.getWidth(), buttonHeight);

    for (auto index = (int) choices.size() - 1; index >= 0; --index)
    {
        choices[(size_t) index]->setBounds (row.removeFromRight (buttonWidth));

        if (index > 0)
            row.removeFromRight (gap);
    }
}
