#include "SignalChainView.h"
#include "FaceplateArt.h"
#include "CustomLookAndFeel.h"

using rigx::RoutingPlan;
using namespace palette;

namespace
{
constexpr int edge = 34, cardHeight = 84, footer = 25, grid = 24;
}

SignalChainView::SignalChainView(rigx::GraphEngine& g) : graph(g)
{
    setName("Signal chain");
    setWantsKeyboardFocus(true);
    setHelpText("Left and right move between slots. Home and End jump to the first and last. "
                "Enter searches the Library for an empty slot. B toggles bypass.");
    for (std::size_t i = 0; i < buttons.size(); ++i)
    {
        const auto id = RoutingPlan::split + i;
        auto& button = buttons[i];
        button.setName(title(id));
        button.setButtonText(title(id));
        button.setTooltip(i % 2 == 0 ? "Split settings" : "Mixer settings");
        ui::setLook(button, ui::Look::node);
        button.onClick = [this, id] { select(id); };
        addChildComponent(button);
    }
}

void SignalChainView::describeSlot()
{
    const auto* slot=graph.getSlot(selected);
    if (!slot) { setTitle("Signal chain, "+title(selected)); return; }
    auto label="Signal chain, slot "+juce::String(int(selected+1))+" of "+juce::String(int(graph.routing().count));
    label+=slot->occupied ? ", "+title(selected)+(slot->bypassed?", bypassed":", active") : ", empty";
    for (auto& check:checks) if (check.slot==selected) label+=", "+check.message;
    setTitle(label);
}

void SignalChainView::focusGained(FocusChangeType)
{
    describeSlot();
    if (auto* view=findParentComponentOfClass<juce::Viewport>()) reveal(*view,selected);
    repaint();
}

bool SignalChainView::keyPressed(const juce::KeyPress& key)
{
    if (!isEnabled() || key.getModifiers().isAnyModifierKeyDown() ||
        (hasKeyboardFocus(true) && !hasKeyboardFocus(false))) return false;
    const auto count=graph.routing().count;
    if (!count || !select) return false;
    auto i=std::min(selected,count-1);
    if (key==juce::KeyPress::homeKey) i=0;
    else if (key==juce::KeyPress::endKey) i=count-1;
    else if (key==juce::KeyPress::leftKey) i=i==0?0:i-1;
    else if (key==juce::KeyPress::rightKey) i=std::min(i+1,count-1);
    else if (selected<count && key==juce::KeyPress::returnKey && !graph.getSlot(selected)->occupied && searchLibrary)
    {
        searchLibrary();
        return true;
    }
    else if (selected<count && key.getKeyCode()=='B' && graph.getSlot(selected)->occupied && bypass)
    {
        bypass(selected);
        describeSlot();
        return true;
    }
    else return false;
    select(i);
    return true;
}

void SignalChainView::highlight(std::size_t i)
{
    selected = i;
    describeSlot();
    for (std::size_t j = 0; j < buttons.size(); ++j)
        buttons[j].setToggleState(i == RoutingPlan::split + j, juce::dontSendNotification);
    refresh();
    repaint();
}

juce::String SignalChainView::title(std::size_t i) const
{
    if (i >= RoutingPlan::split)
        return juce::String(i % 2 == 0 ? "SPLIT" : "MIX") + (i >= RoutingPlan::split + 2 ? " 2" : "");
    if (auto* effect = graph.hostedEffect(i))
        return effect->descriptor().displayName;
    const auto& slot = *graph.getSlot(i);
    if (slot.unavailable.isObject()) return "Missing";
    if (const auto* effect = rigx::nativeEffect(slot.type))
        return effect->name;
    if (slot.type == rigx::BuiltInType::gate)
        return "Noise Gate";
    if (slot.type == rigx::BuiltInType::dualIR)
        return "Dual IR";
    return slot.occupied ? slot.fileA.getFileNameWithoutExtension() : "+";
}

juce::Colour SignalChainView::tint(std::size_t i) const
{
    return i < graph.routing().count ? ui::tint(graph.getSlot(i)->path) : gold;
}

void SignalChainView::fit(juce::Viewport& view)
{
    const auto& plan = graph.routing();
    const auto width = plan.columns * 84 + 2 * edge, height = plan.rows * 118 + 24;
    const int bar = view.getScrollBarThickness();
    const bool wide = width > view.getWidth(), tall = height > view.getHeight();
    // A scroll offset left over from a larger layout would keep both scrollbars alive.
    view.setViewPosition(wide ? view.getViewPositionX() : 0, tall ? view.getViewPositionY() : 0);
    setSize(std::max(width, view.getWidth() - (tall ? bar : 0)),
            std::max(height, view.getHeight() - (wide ? bar : 0)));
    resized();
    bool changed = false;
    for (std::size_t i = 0; i < plan.count; ++i)
    {
        auto name = graph.getSlot(i)->occupied ? title(i) : juce::String();
        if (primed && name != shown[i])
        {
            glow[i].pulse = 1;
            changed = true;
        }
        shown[i] = std::move(name);
    }
    if (changed)
        sweep = 0;
    primed = true;
    refresh();
    repaint();
}

void SignalChainView::reveal(juce::Viewport& view, std::size_t i) const
{
    const auto card = cards.at(i);
    if (! view.getViewArea().contains(card))
        view.setViewPosition(card.getCentreX() - view.getViewWidth() / 2,
                             card.getCentreY() - view.getViewHeight() / 2);
}

void SignalChainView::refresh()
{
    const bool smooth = isShowing() && ui::motion();
    if (step(! smooth))
    {
        repaint();
        if (smooth)
            startTimerHz(60);
    }
}

void SignalChainView::timerCallback()
{
    if (step(false))
        repaint();
    else
        stopTimer();
}

bool SignalChainView::step(bool snap)
{
    bool moved = false;
    const auto ease = [&](float& value, float to, float rate)
    {
        if (value == to)
            return;
        value = snap || std::abs(to - value) < 0.02f ? to : value + (to - value) * rate;
        moved = true;
    };
    for (std::size_t i = 0; i < graph.routing().count; ++i)
    {
        const auto& slot = *graph.getSlot(i);
        ease(glow[i].power, slot.occupied && ! slot.bypassed ? 1.f : 0.f, 0.25f);
        ease(glow[i].focus, selected == i ? 1.f : 0.f, 0.3f);
        ease(glow[i].pulse, 0, 0.1f);
    }
    if (sweep < 1)
    {
        sweep = snap ? 1 : std::min(1.f, sweep + 0.03f);
        moved = true;
    }
    return moved;
}

void SignalChainView::resized()
{
    const auto& plan = graph.routing();
    const int span = (getWidth() - 2 * edge) / plan.columns;
    const int offset = (getWidth() - plan.columns * span) / 2;
    const int pitch = std::min(146, (getHeight() - 24) / plan.rows);
    const int mid = getHeight() / 2 + 9;
    for (std::size_t i = 0; i < RoutingPlan::input; ++i)
    {
        const auto pos = plan.positions[i];
        const int x = offset + pos.column * span + span / 2;
        const int y = mid + (pos.row - plan.rows + 1) * pitch / 2;
        if (i < RoutingPlan::limit)
            cards[i] = juce::Rectangle<int>(std::min(148, span - 12), cardHeight).withCentre({ x, y });
        else
        {
            auto& button = buttons[i - RoutingPlan::split];
            button.setVisible(plan.branches[(i - RoutingPlan::split) / 2] > 0);
            cards[i] = juce::Rectangle<int>(std::min(72, span - 6), 26).withCentre({ x, y });
            button.setBounds(cards[i]);
        }
    }
    cards[RoutingPlan::input] = { edge / 2, mid, 0, 0 };
    cards[RoutingPlan::output] = { getWidth() - edge / 2, mid, 0, 0 };
}

void SignalChainView::paint(juce::Graphics& g)
{
    const auto& plan = graph.routing();
    const auto clip = g.getClipBounds();
    g.setColour(control);
    for (int y = clip.getY() / grid * grid + grid / 2; y < clip.getBottom(); y += grid)
        for (int x = clip.getX() / grid * grid + grid / 2; x < clip.getRight(); x += grid)
            g.fillRect(x, y, 1, 1);

    const ui::SignalRoutes routes(plan);
    std::vector<juce::Path> wires;
    wires.reserve(plan.edges.size());
    for (const auto& e : plan.edges)
    {
        const auto a = cards[e.from].getCentre().toFloat(), b = cards[e.to].getCentre().toFloat();
        const bool fork = e.from == RoutingPlan::split || e.from == RoutingPlan::split + 2;
        const float elbow = fork ? a.x : b.x;
        juce::Path wire;
        wire.startNewSubPath(a);
        auto last = a;
        for (const auto point : { juce::Point<float>(elbow, a.y), juce::Point<float>(elbow, b.y), b })
            if (point != last)
            {
                wire.lineTo(point);
                last = point;
            }
        wire = wire.createPathWithRoundedCorners(10);
        const auto colour = tint(fork ? e.to : e.from);
        const bool traced=routes.through(e,selected);
        g.setColour(colour.withAlpha(traced?.16f:.045f));
        g.strokePath(wire, juce::PathStrokeType(6));
        g.setColour(colour.withAlpha(traced?.96f:.42f));
        g.strokePath(wire, juce::PathStrokeType(1.75f));
        // Show direction on the horizontal run, clear of the branch elbows.
        if (traced)
        {
            const float left=fork ? a.x+10.f : float(cards[e.from].getRight());
            const float right=!fork && a.y!=b.y ? b.x-10.f : float(cards[e.to].getX());
            if (right-left>=11.f)
            {
                const float x=(left+right)*.5f, y=fork?b.y:a.y;
                juce::Path arrow;
                arrow.addTriangle(x-2.5f,y-3.5f,x+3.f,y,x-2.5f,y+3.5f);
                g.fillPath(arrow);
            }
        }
        wires.push_back(std::move(wire));
    }
    if (sweep < 1)
    {
        // A single highlight travels input to output after the rig changes.
        const float x = sweep * float(getWidth() + 280) - 140;
        juce::ColourGradient shine(juce::Colours::transparentWhite, x - 140, 0,
                                   juce::Colours::transparentWhite, x + 140, 0, false);
        shine.addColour(0.5, juce::Colours::white.withAlpha(0.8f));
        g.setGradientFill(shine);
        for (const auto& wire : wires)
            g.strokePath(wire, juce::PathStrokeType(2));
    }

    for (const auto id : { RoutingPlan::input, RoutingPlan::output })
    {
        const auto point = cards[id].getCentre().toFloat();
        const auto jack = juce::Rectangle<float>(11, 11).withCentre(point);
        g.setColour(base);
        g.fillEllipse(jack);
        g.setColour(gold);
        g.drawEllipse(jack, 1.5f);
        g.fillEllipse(jack.reduced(3.5f));
        g.setColour(muted);
        g.setFont(ui::caps(8.5f));
        g.drawText(id == RoutingPlan::input ? "IN" : "OUT",
                   juce::Rectangle<float>(float(edge), 12).withCentre({ point.x, point.y - 17 }),
                   juce::Justification::centred, false);
    }

    const auto lane = ui::caps(9.5f);
    for (const auto& section : plan.sections)
    {
        const auto first = cards[section.start], last = cards[section.start + section.size - 1];
        const auto name = section.name.toUpperCase();
        const auto colour = tint(section.start);
        const int width = ui::width(lane, name) + 8;
        g.setFont(lane);
        g.setColour(colour);
        g.drawText(name, first.getX(), first.getY() - 20, width, 12, juce::Justification::left, false);
        g.setColour(colour.withAlpha(0.22f));
        g.fillRect(first.getX() + width, first.getY() - 14, std::max(0, last.getRight() - first.getX() - width), 1);
    }

    for (std::size_t i = 0; i < plan.count; ++i)
    {
        const auto r = cards[i].toFloat();
        const auto& slot = *graph.getSlot(i);
        const auto colour = tint(i);
        const auto& a = glow[i];
        const bool over = hover == int(i), aim = target == int(i), ghost = lifted == int(i);
        const auto number = juce::String(int(i + 1)).paddedLeft('0', 2);
        // A host session can restore a slot as occupied without its block.
        const auto name = slot.occupied ? title(i) : juce::String();
        auto body = cards[i].reduced(9, 0);
        auto top = body.removeFromTop(22);
        auto foot = body.removeFromBottom(footer);
        if (ghost)
            g.beginTransparencyLayer(0.35f);
        if (a.focus > 0)
        {
            g.setColour(colour.withAlpha(0.13f * a.focus));
            g.fillRoundedRectangle(r.expanded(3), ui::cardRadius + 3);
        }
        if (slot.occupied)
        {
            const auto* fx = graph.hostedEffect(i);
            const auto* model = ui::finishFor(slot.type);
            const auto enamel = ui::finish(name, fx ? fx->descriptor().theme : juce::String(),
                                           model && ! fx ? model->colour() : juce::Colour());
            g.setGradientFill(juce::ColourGradient(raised.interpolatedWith(enamel, (over ? 0.6f : 0.43f) * a.power),
                                                   0, r.getY(), raised, 0, r.getBottom(), false));
            g.fillRoundedRectangle(r, ui::cardRadius);
            g.setColour(aim ? text : (over ? rule.brighter(0.35f) : rule).interpolatedWith(colour, a.focus));
            g.drawRoundedRectangle(r.reduced(0.5f), ui::cardRadius, 1 + 0.5f * a.focus);
            g.setColour(enamel.brighter(0.4f).withAlpha(0.3f + 0.7f * a.power));
            g.fillRoundedRectangle(r.getX() + 1, r.getY() + 9, 2, r.getHeight() - 18, 1);

            g.setFont(lane);
            g.setColour(colour.withAlpha(0.45f + 0.55f * a.power));
            g.drawText(number, top, juce::Justification::centredLeft, false);
            g.setFont(ui::caps(8.5f));
            g.setColour(faint.interpolatedWith(muted, a.power));
            auto warning=std::find_if(checks.begin(),checks.end(),[i](const auto& check){ return check.slot==i; });
            if (warning!=checks.end())
            {
                g.setColour(warning->missing ? alert : gold);
                g.drawText(warning->missing ? "MISSING" : "! CHECK",top,juce::Justification::centredRight,false);
            }
            else if (name.isNotEmpty())
                g.drawText(slot.type==rigx::BuiltInType::powerAmp ? "PWR" : ui::categories[ui::group(graph, i)].code, top, juce::Justification::centredRight, false);

            g.setColour(rule.withAlpha(0.6f));
            g.fillRect(foot.getX(), foot.getY(), foot.getWidth(), 1);
            ui::led(g, { float(foot.getX()) + 4, float(foot.getCentreY()) + 0.5f }, live, a.power);
            g.setColour(over && hoverFoot ? text : faint.interpolatedWith(muted, a.power));
            g.drawText(slot.bypassed ? "BYPASS" : "ON", foot.withTrimmedLeft(14),
                       juce::Justification::centredLeft, false);

            g.setFont(ui::font(12.5f, true));
            g.setColour(name.isEmpty() ? faint : muted.interpolatedWith(text, a.power));
            const bool capture=slot.type==rigx::BuiltInType::nam || slot.type==rigx::BuiltInType::aidax;
            auto shownName=model && !capture ? juce::String(model->name) : name;
            g.drawFittedText(shownName.isEmpty() ? "Unloaded" : shownName, body, juce::Justification::centred, 2, 0.85f);
        }
        else
        {
            // The wire stays faintly visible: an empty slot passes signal straight through.
            g.setColour(ui::studio::deck.withAlpha(0.9f));
            g.fillRoundedRectangle(r, ui::cardRadius);
            const auto ink = aim ? colour : over ? muted : faint.interpolatedWith(colour, a.focus);
            juce::Path outline, dashed;
            outline.addRoundedRectangle(r.reduced(0.5f), ui::cardRadius);
            const float dashes[] { 4, 3 };
            juce::PathStrokeType(1).createDashedStroke(dashed, outline, dashes, 2);
            g.setColour(ink);
            g.fillPath(dashed);
            g.setFont(lane);
            g.setColour(colour.withAlpha(0.55f));
            g.drawText(number, top, juce::Justification::centredLeft, false);
            const auto plus = juce::Rectangle<float>(22, 22).withCentre(r.getCentre());
            g.setColour(base);
            g.fillEllipse(plus);
            g.setColour(ink);
            g.drawEllipse(plus, 1);
            g.fillRect(plus.getCentreX() - 4, plus.getCentreY() - 0.5f, 8.f, 1.f);
            g.fillRect(plus.getCentreX() - 0.5f, plus.getCentreY() - 4, 1.f, 8.f);
            g.setFont(ui::caps(8.5f));
            g.setColour(aim || a.focus > .5f ? colour : muted);
            g.drawText(aim ? "DROP" : over ? "SELECT" : "EMPTY", foot, juce::Justification::centred, false);
        }
        if (aim)
        {
            g.setColour(colour.withAlpha(0.14f));
            g.fillRoundedRectangle(r, ui::cardRadius);
        }
        if (aim && slot.occupied && !ghost)
        {
            auto badge=foot.toFloat().reduced(0,3);
            g.setColour(ui::studio::well);
            g.fillRoundedRectangle(badge,3);
            g.setColour(gold);
            g.setFont(ui::caps(9));
            g.drawText(lifted>=0?"SWAP":"LOAD",badge,juce::Justification::centred,false);
        }
        if (a.pulse > 0)
        {
            g.setColour(colour.withAlpha(0.3f * a.pulse));
            g.fillRoundedRectangle(r, ui::cardRadius);
            g.setColour(colour.withAlpha(0.7f * a.pulse));
            g.drawRoundedRectangle(r.expanded(5 * (1 - a.pulse)), ui::cardRadius + 5 * (1 - a.pulse), 1.5f);
        }
        if (selected==i && hasKeyboardFocus(false))
        {
            g.setColour(ui::studio::champagne);
            g.drawRoundedRectangle(r.expanded(3),ui::cardRadius+3,1.8f);
        }
        if (ghost)
            g.endTransparencyLayer();
    }
}

int SignalChainView::hit(juce::Point<int> pos) const
{
    for (std::size_t i = 0; i < graph.routing().count; ++i)
        if (cards[i].contains(pos))
            return int(i);
    return -1;
}

int SignalChainView::midiFooter(juce::Point<int> p,juce::Rectangle<int>& box) const
{
    int i=hit(p);
    if(i<0 || !graph.getSlot(size_t(i))->occupied) return -1;
    box=cards[size_t(i)].withTop(cards[size_t(i)].getBottom()-footer);
    return box.contains(p)?i:-1;
}

void SignalChainView::mouseDown(const juce::MouseEvent& e)
{
    dragging = hit(e.getPosition());
    if (dragging < 0)
        return;
    const auto i = std::size_t(dragging);
    select(i);
    if (!graph.getSlot(i)->occupied && e.getNumberOfClicks()==2 && searchLibrary)
    {
        dragging=-1;
        searchLibrary();
        return;
    }
    // Empty slots have no power footer, so only loaded blocks toggle bypass.
    if (graph.getSlot(i)->occupied && e.y >= cards[i].getBottom() - footer)
    {
        dragging = -1;
        bypass(i);
        refresh();
    }
}

void SignalChainView::mouseDrag(const juce::MouseEvent& e)
{
    if (dragging >= 0 && e.getDistanceFromDragStart() > 5)
        if (auto* d = juce::DragAndDropContainer::findParentDragContainerFor(this))
        {
            auto image = createComponentSnapshot(cards[std::size_t(dragging)]);
            image.multiplyAllAlphas(0.88f);
            d->startDragging(dragging, this, juce::ScaledImage(image));
            lifted = dragging;
            dragging = -1;
            repaint();
        }
}

void SignalChainView::mouseUp(const juce::MouseEvent&)
{
    if (lifted >= 0)
    {
        lifted = -1;
        repaint();
    }
}

void SignalChainView::mouseMove(const juce::MouseEvent& e)
{
    const int card = hit(e.getPosition());
    const bool foot = card >= 0 && e.y >= cards[std::size_t(card)].getBottom() - footer;
    if (card != hover || foot != hoverFoot)
    {
        hover = card;
        hoverFoot = foot;
        repaint();
    }
}

void SignalChainView::mouseExit(const juce::MouseEvent&)
{
    if (hover >= 0)
    {
        hover = -1;
        repaint();
    }
}

juce::String SignalChainView::getTooltip()
{
    if (hover < 0 || std::size_t(hover) >= graph.routing().count)
        return {};
    const auto i = std::size_t(hover);
    const auto& slot = *graph.getSlot(i);
    if (! slot.occupied)
        return "Double-click to search the Library or drop a block here.";
    if (title(i).isEmpty())
        return "This block was not restored with the session: remove it or load a block here";
    if (hoverFoot)
        return slot.bypassed ? "Enable " + title(i) : "Bypass " + title(i);
    for (auto& check:checks)
        if (check.slot==i) return title(i)+"  /  "+check.message;
    return title(i) + "  -  " + (slot.type==rigx::BuiltInType::powerAmp ? "Power Amp" : ui::categories[ui::group(graph, i)].name);
}

bool SignalChainView::isInterestedInDragSource(const SourceDetails& d) { return d.description.isInt(); }
void SignalChainView::itemDragMove(const SourceDetails& d)
{
    if (auto* view = findParentComponentOfClass<juce::Viewport>())
    {
        const auto point = view->getLocalPoint(this, d.localPosition);
        view->autoScroll(point.x, point.y, 32, 18);
    }
    target = hit(d.localPosition);
    repaint();
}
void SignalChainView::itemDragExit(const SourceDetails&) { target = -1; repaint(); }
void SignalChainView::itemDropped(const SourceDetails& d)
{
    itemDragExit(d);
    if (const int i = hit(d.localPosition); i >= 0)
        drop(int(d.description), std::size_t(i));
}
