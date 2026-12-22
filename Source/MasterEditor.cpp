#include "MasterEditor.h"
#include "ScaledEditor.h"
#include "../Modules/Opto/PluginProcessor.h"
#include "../Modules/Bus/PluginProcessor.h"
#include "../Modules/Trio/PluginProcessor.h"
#include "../Modules/Referenz/PluginProcessor.h"

using namespace vintage;

namespace
{
juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }
const juce::Colour graphite (0xff2b2d31), steel (0xffc9ccd1);
constexpr int W = 1360, H = 880;
constexpr int tileY = 96, powerY = 138;
}

MasterAudioProcessorEditor::MasterAudioProcessorEditor (MasterAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    for (int i = 0; i < numItems; ++i)
    {
        auto& t = tiles[(size_t) i];
        t.key.setButtonText (MasterAudioProcessor::itemInfos()[(size_t) i].title);
        t.key.setColour (juce::TextButton::buttonOnColourId, gold);
        t.key.getProperties().set ("noLamp", true);
        t.key.onClick = [this, i] { if (! suppressClick) selectModule (i); suppressClick = false; };
        if (i < numMovable)
        {
            t.key.addMouseListener (this, false);
            t.key.setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            t.key.setTooltip (u8 ("Klicken: bearbeiten \xc2\xb7 Ziehen: in der Kette verschieben"));
        }
        t.key.addAndMakeVisible (t.meter);
        addAndMakeVisible (t.key);
        t.power.setButtonText ("x");
        t.power.getProperties().set ("lamp", (int) lampRed.getARGB());
        t.power.setColour (juce::ToggleButton::textColourId, logo);
        addAndMakeVisible (t.power);
        t.attachment = std::make_unique<ButtonAttachment> (proc.apvts, MasterAudioProcessor::onParamID (i), t.power);
    }
    shownOrder = proc.getOrder();

    // Master-Presets
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        programBox.addItem (proc.getProgramName (i), i + 1);
    programBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    programBox.onChange = [this]
    {
        proc.setCurrentProgram (programBox.getSelectedId() - 1);
        shownOrder = proc.getOrder();
        layoutTiles (shownOrder);
        if (rackMode) return;     // die Streifen folgen den Parametern von selbst
        const int s = selected;
        selected = -1;
        selectModule (s);
    };
    programBox.getProperties().set ("plate", true);
    addAndMakeVisible (programBox);

    for (auto* b : { &compareButton, &refButton })
    {
        b->setClickingTogglesState (true);
        b->setColour (juce::TextButton::buttonOnColourId, gold);
        addAndMakeVisible (*b);
    }
    compareButton.setButtonText ("VERGLEICH");
    compareButton.setTooltip (u8 ("Unbearbeitetes Signal h\xc3\xb6ren \xe2\x80\x93 automatisch gleich laut wie die Kette"));
    compareAttachment = std::make_unique<ButtonAttachment> (proc.apvts, "compare", compareButton);
    refButton.setButtonText ("REFERENZ");
    refButton.setTooltip (u8 ("Zum Referenzsong umschalten (im Modul REFERENZ laden)"));
    if (auto* rp = dynamic_cast<ReferenzAudioProcessor*> (proc.getItemProcessor (MasterAudioProcessor::referenz)))
        refAttachment = std::make_unique<ButtonAttachment> (rp->apvts, "ref", refButton);

    outSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    outSlider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    outSlider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    outSlider.getProperties().set ("noScale", true);
    outSlider.setDoubleClickReturnValue (true, 0.0);
    addAndMakeVisible (outSlider);
    outAttachment = std::make_unique<SliderAttachment> (proc.apvts, "out", outSlider);

    // Mix-Regler der drei Kompressoren (steuern direkt die Module)
    juce::AudioProcessorValueTreeState* trees[3] = { nullptr, nullptr, nullptr };
    if (auto* o = dynamic_cast<OptoAudioProcessor*> (proc.getItemProcessor (MasterAudioProcessor::opto))) trees[0] = &o->apvts;
    if (auto* b = dynamic_cast<BusAudioProcessor*> (proc.getItemProcessor (MasterAudioProcessor::bus)))   trees[1] = &b->apvts;
    if (auto* t = dynamic_cast<TrioAudioProcessor*> (proc.getItemProcessor (MasterAudioProcessor::trio))) trees[2] = &t->apvts;
    for (size_t k = 0; k < 3; ++k)
    {
        auto& s = mixKnobs[k];
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        s.getProperties().set ("noScale", true);
        s.setDoubleClickReturnValue (true, 100.0);
        s.setTooltip ("Mix (Parallelkompression)");
        addAndMakeVisible (s);
        if (trees[k] != nullptr)
            mixAttachments[k] = std::make_unique<SliderAttachment> (*trees[k], "mix", s);
    }

    for (auto* b : { &rackButton, &singleButton })
    {
        b->getProperties().set ("noLamp", true);
        b->setColour (juce::TextButton::buttonOnColourId, gold);
        addAndMakeVisible (*b);
    }
    rackButton.setButtonText ("RACK");
    rackButton.setTooltip ("Alle eingeschalteten Module untereinander zeigen");
    singleButton.setButtonText ("EINZELN");
    singleButton.setTooltip (juce::String (juce::CharPointer_UTF8 ("Ein Modul gro\xc3\x9f zeigen")));
    auto choose = [this] (bool on)
    {
        setRackMode (on);
        proc.apvts.state.setProperty ("rack", on, nullptr);
        kb::ScaledEditor::sharedSettings().setValue ("masterRack", on);   // Vorgabe für neue Instanzen
    };
    rackButton.onClick   = [choose] { choose (true); };
    singleButton.onClick = [choose] { choose (false); };
    rackView.onOpen = [this, choose] (int item) { selected = item; choose (false); };
    addChildComponent (rackView);

    addAndMakeVisible (vuLeft);
    addAndMakeVisible (vuRight);
    addAndMakeVisible (moduleHolder);
    addAndMakeVisible (modulePresets);

    setSize (W, H);
    selected = juce::jlimit (0, numItems - 1, (int) proc.apvts.state.getProperty ("selected", (int) MasterAudioProcessor::limit));
    setRackMode ((bool) proc.apvts.state.getProperty ("rack", kb::ScaledEditor::sharedSettings().getBoolValue ("masterRack", false)));
    startTimerHz (30);
}

MasterAudioProcessorEditor::~MasterAudioProcessorEditor()
{
    stopTimer();
    if (moduleEditor != nullptr) moduleEditor->removeComponentListener (this);
    moduleEditor.reset();
    setLookAndFeel (nullptr);
}

void MasterAudioProcessorEditor::setRackMode (bool on)
{
    rackMode = on;
    rackButton.setToggleState (on, juce::dontSendNotification);
    singleButton.setToggleState (! on, juce::dontSendNotification);
    modulePresets.setVisible (! on);
    moduleHolder.setVisible (! on);
    for (auto& k : mixKnobs) k.setVisible (! on);     // im Rack steckt der Mix in den Streifen
    rackView.setVisible (on);
    if (on)
    {
        if (moduleEditor != nullptr) moduleEditor->removeComponentListener (this);
        moduleEditor.reset();
        for (auto& t : tiles)
            t.key.setToggleState (false, juce::dontSendNotification);
        rackView.clearReveal();
        rackView.sync();
        repaint();
    }
    else
        selectModule (selected);
}

void MasterAudioProcessorEditor::selectModule (int index)
{
    if (index == selected && ! rackMode && moduleEditor != nullptr)
        return;
    selected = index;
    proc.apvts.state.setProperty ("selected", index, nullptr);
    for (int i = 0; i < numItems; ++i)
        tiles[(size_t) i].key.setToggleState (i == index, juce::dontSendNotification);

    if (moduleEditor != nullptr) moduleEditor->removeComponentListener (this);
    moduleEditor.reset();
    if (rackMode)
    {
        rackView.reveal (index);
        return;
    }
    auto* module = proc.getItemProcessor (index);
    moduleEditor.reset (module->createEditorIfNeeded());
    const juce::String title (MasterAudioProcessor::itemInfos()[(size_t) index].title);
    modulePresets.setTarget (module, kb::PresetBar::deviceFromTitle (title));
    modulePresets.setTitleText ("MODUL " + title);
    if (moduleEditor != nullptr)
    {
        moduleHolder.addAndMakeVisible (*moduleEditor);
        moduleEditor->addComponentListener (this);
    }
    layoutModuleEditor();
    repaint();
}

void MasterAudioProcessorEditor::componentMovedOrResized (juce::Component&, bool, bool wasResized)
{
    if (wasResized) layoutModuleEditor();
}

void MasterAudioProcessorEditor::layoutModuleEditor()
{
    moduleHolder.setBounds (moduleArea);
    if (moduleEditor == nullptr || moduleArea.isEmpty())
        return;
    const int w = moduleEditor->getWidth(), h = moduleEditor->getHeight();
    const float s = juce::jmin (1.0f, (float) moduleArea.getWidth() / (float) w, (float) moduleArea.getHeight() / (float) h);
    const float x = ((float) moduleArea.getWidth() - (float) w * s) * 0.5f;
    const float y = ((float) moduleArea.getHeight() - (float) h * s) * 0.5f;
    moduleEditor->setTopLeftPosition (0, 0);
    moduleEditor->setTransform (juce::AffineTransform::scale (s).translated (x, y));
}

void MasterAudioProcessorEditor::timerCallback()
{
    if (! dragging && proc.getOrder() != shownOrder)
    {
        shownOrder = proc.getOrder();
        layoutTiles (shownOrder);
        repaint();
    }
    if (programBox.getSelectedId() != proc.getCurrentProgram() + 1)
        programBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);

    constexpr float dt = 1.0f / 30.0f;
    levels.update (rackModel, proc.inputPeak, proc.itemPeak.data(), dt);
    for (int i = 0; i < rackModel.numItems(); ++i)
        tiles[(size_t) i].meter.set (levels.outDb[(size_t) i], levels.reduction[(size_t) i], rackModel.isOn (i));
    if (rackMode)
    {
        rackView.sync();
        rackView.update (levels);
    }
    vuLeft.update (proc.vuL.load(), proc.meterL.exchange (0.0f), dt);
    vuRight.update (proc.vuR.load(), proc.meterR.exchange (0.0f), dt);

    // Reduktionsbalken: schnell hoch, langsam zurück
    const auto r = proc.getReductions();
    auto follow = [] (float& s, float v) { s = v > s ? v : s + (v - s) * 0.25f; };
    follow (shownGr.opto, r.opto); follow (shownGr.bus, r.bus); follow (shownGr.trioLow, r.trioLow);
    follow (shownGr.trioMid, r.trioMid); follow (shownGr.trioHigh, r.trioHigh); follow (shownGr.limit, r.limit);
    if (! rackMode) repaint (overview.expanded (4));

    const juce::String cmpText = proc.apvts.getRawParameterValue ("compare")->load() > 0.5f
        ? u8 ("UNBEARBEITET (") + (proc.matchDb.load() >= 0 ? "+" : "") + juce::String (proc.matchDb.load(), 1) + " dB)"
        : juce::String ("VERGLEICH");
    if (compareButton.getButtonText() != cmpText) compareButton.setButtonText (cmpText);

    for (int i = 0; i < numItems; ++i)
    {
        auto& key = tiles[(size_t) i].key;
        const float alpha = proc.isItemOn (i) ? 1.0f : 0.55f;
        if (std::abs (key.getAlpha() - alpha) > 0.01f && i != dragItem)
            key.setAlpha (alpha);
    }
}

//==============================================================================
juce::Rectangle<int> MasterAudioProcessorEditor::tileBounds (int position) const
{
    const int x0 = 24, w = getWidth() - 48, gap = 14;
    const int tw = (w - gap * (numItems - 1)) / numItems;
    return { x0 + position * (tw + gap), tileY, tw, 38 };
}

void MasterAudioProcessorEditor::layoutTiles (const Order& order, int skipItem)
{
    auto place = [this] (int item, int pos)
    {
        auto& t = tiles[(size_t) item];
        const auto b = tileBounds (pos);
        t.key.setBounds (b);
        t.meter.setBounds (7, b.getHeight() - 11, b.getWidth() - 14, 9);
        t.power.setBounds (b.getCentreX() - 46, powerY, 92, 32);
    };
    for (int pos = 0; pos < numMovable; ++pos)
        if (order[(size_t) pos] != skipItem)
            place (order[(size_t) pos], pos);
    place (MasterAudioProcessor::lautheit, numMovable);
    place (MasterAudioProcessor::referenz, numMovable + 1);
}

int MasterAudioProcessorEditor::itemForComponent (juce::Component* c) const
{
    for (int i = 0; i < numItems; ++i)
        if (&tiles[(size_t) i].key == c) return i;
    return -1;
}

void MasterAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    dragItem = itemForComponent (e.eventComponent);
    dragging = false;
    suppressClick = false;
    if (dragItem >= 0)
        dragGrabX = e.getEventRelativeTo (this).x - tiles[(size_t) dragItem].key.getX();
}

void MasterAudioProcessorEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragItem < 0 || dragItem >= numMovable)
        return;
    if (! dragging)
    {
        if (e.getDistanceFromDragStart() < 6) return;
        dragging = true;
        suppressClick = true;
        tiles[(size_t) dragItem].key.toFront (false);
        tiles[(size_t) dragItem].power.toFront (false);
    }
    const auto pos = e.getEventRelativeTo (this).getPosition();
    auto& t = tiles[(size_t) dragItem];
    const int x = juce::jlimit (tileBounds (0).getX(), tileBounds (numMovable - 1).getX(), pos.x - dragGrabX);
    t.key.setTopLeftPosition (x, tileY - 6);
    t.power.setTopLeftPosition (x + t.key.getWidth() / 2 - 46, powerY - 6);
    t.key.setAlpha (0.9f);

    const int step = tileBounds (1).getX() - tileBounds (0).getX();
    const int target = juce::jlimit (0, numMovable - 1, (x + t.key.getWidth() / 2 - tileBounds (0).getX()) / step);
    Order o {};
    int k = 0;
    for (int item : shownOrder)
        if (item != dragItem) o[(size_t) k++] = item;
    for (int i = numMovable - 1; i > target; --i) o[(size_t) i] = o[(size_t) i - 1];
    o[(size_t) target] = dragItem;
    if (o != dragOrder)
    {
        dragOrder = o;
        layoutTiles (dragOrder, dragItem);
        repaint();
    }
}

void MasterAudioProcessorEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragging)
    {
        proc.setOrder (dragOrder);
        shownOrder = proc.getOrder();
        dragging = false;
        layoutTiles (shownOrder);
        repaint();
    }
    dragItem = -1;
}

//==============================================================================
void MasterAudioProcessorEditor::renderTolex()
{
    // Graphit-Bezug (Mastering-Farbe)
    tolexImage = juce::Image (juce::Image::RGB, juce::jmax (1, getWidth()), juce::jmax (1, getHeight()), false);
    juce::Image::BitmapData data (tolexImage, juce::Image::BitmapData::writeOnly);
    juce::Random rnd (11);
    for (int y = 0; y < tolexImage.getHeight(); ++y)
        for (int x = 0; x < tolexImage.getWidth(); ++x)
        {
            const int weave = ((x + y) % 4 == 0 || (x - y + 4096) % 4 == 0) ? -4 : 0;
            const int n = rnd.nextInt (11) - 5 + weave;
            data.setPixelColour (x, y, juce::Colour ((juce::uint8) juce::jlimit (0, 255, 34 + n),
                                                     (juce::uint8) juce::jlimit (0, 255, 36 + n),
                                                     (juce::uint8) juce::jlimit (0, 255, 40 + n)));
        }
}

void MasterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.drawImageAt (tolexImage, 0, 0);

    const auto scriptF = lnf.scriptFont (48.0f);
    const auto logoArea = juce::Rectangle<float> (30.0f, 4.0f, 320.0f, 64.0f);
    g.setFont (scriptF);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawText ("Klangbild", logoArea.translated (2.0f, 3.0f), juce::Justification::centredLeft);
    g.setColour (steel);
    g.drawText ("Klangbild", logoArea, juce::Justification::centredLeft);
    const float sw = (float) juce::GlyphArrangement::getStringWidthInt (scriptF, "Klangbild");
    g.setColour (gold);
    g.setFont (lnf.labelFont (22.0f, 0.35f));
    g.drawText ("MASTER", juce::Rectangle<float> (logoArea.getX() + sw + 12.0f, 24.0f, 200.0f, 32.0f), juce::Justification::centredLeft);
    g.setColour (steel.withAlpha (0.45f));
    g.setFont (lnf.labelFontRegular (12.0f));
    g.drawText (rackMode ? u8 ("Name im Streifen anklicken: gro\xc3\x9f \xc3\xb6" "ffnen \xc2\xb7 Kachel ziehen: verschieben")
                         : u8 ("Klicken: bearbeiten \xc2\xb7 Ziehen: in der Kette verschieben \xc2\xb7 Lautheit und Referenz bleiben am Ende"),
                juce::Rectangle<float> (34.0f, 70.0f, 640.0f, 16.0f), juce::Justification::centredLeft);

    // Beschriftungen Kopfzeile
    g.setColour (gold.withAlpha (0.85f));
    g.setFont (lnf.labelFont (11.0f, 0.2f));
    g.drawText ("MASTER-PRESET", programBox.getBounds().toFloat().translated (0, -17.0f).withHeight (14.0f), juce::Justification::centredLeft);
    g.drawText ("A/B", compareButton.getBounds().toFloat().translated (0, -17.0f).withHeight (14.0f), juce::Justification::centredLeft);
    const auto ob = outSlider.getBounds().toFloat();
    g.setColour (steel.withAlpha (0.7f));
    g.drawText ("AUSGANG", ob.withY (ob.getBottom() - 4.0f).withHeight (14.0f).expanded (10.0f, 0.0f), juce::Justification::centred);

    // Pfeile im Signalweg
    g.setColour (gold.withAlpha (0.7f));
    for (int i = 0; i + 1 < numItems; ++i)
    {
        const auto a = tileBounds (i).toFloat(), b = tileBounds (i + 1).toFloat();
        const float y = a.getCentreY(), x0 = a.getRight() + 2.0f, x1 = b.getX() - 2.0f;
        g.drawLine (x0, y, x1 - 4.0f, y, 1.6f);
        juce::Path head;
        head.addTriangle (x1, y, x1 - 5.0f, y - 4.0f, x1 - 5.0f, y + 4.0f);
        g.fillPath (head);
    }
    // feste Enden markieren
    {
        const auto a = tileBounds (numMovable).toFloat(), b = tileBounds (numMovable + 1).toFloat();
        const auto r = a.getUnion (b).expanded (6.0f, 4.0f).withTrimmedBottom (-36.0f);
        g.setColour (steel.withAlpha (0.18f));
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        g.setFont (lnf.labelFont (9.5f, 0.2f));
        g.setColour (steel.withAlpha (0.5f));
        g.drawText ("FEST AM ENDE", r.withY (r.getBottom() + 2.0f).withHeight (12.0f), juce::Justification::centred);
    }
    if (dragging)
    {
        const auto pos = (int) std::distance (dragOrder.begin(), std::find (dragOrder.begin(), dragOrder.end(), dragItem));
        g.setColour (gold.withAlpha (0.35f));
        g.drawRoundedRectangle (tileBounds (pos).toFloat().expanded (3.0f), 6.0f, 1.5f);
    }

    // Kompressor-Übersicht (im Rack zeigen die Streifen Reduktion und Mix selbst)
    if (! rackMode)
    {
        const auto ov = overview.toFloat();
        g.setColour (juce::Colour (0xff15171a));
        g.fillRoundedRectangle (ov, 8.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawRoundedRectangle (ov.reduced (0.5f), 8.0f, 1.0f);

        const char* names[] = { "OPTO", "BUS", "TRIO", "LIMIT" };
        const bool on[] = { proc.isItemOn (MasterAudioProcessor::opto), proc.isItemOn (MasterAudioProcessor::bus),
                            proc.isItemOn (MasterAudioProcessor::trio), proc.isItemOn (MasterAudioProcessor::limit) };
        auto bar = [&] (juce::Rectangle<float> r, float db, bool active, const juce::String& label)
        {
            g.setColour (juce::Colour (0xff0a0b0d));
            g.fillRoundedRectangle (r, 3.0f);
            // Skala 0 … 12 dB (von links)
            g.setColour (steel.withAlpha (0.15f));
            for (int d = 3; d < 12; d += 3)
                g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) d / 12.0f), r.getY() + 2.0f, r.getBottom() - 2.0f);
            const float v = juce::jlimit (0.0f, 1.0f, db / 12.0f);
            if (active && v > 0.002f)
            {
                g.setGradientFill (juce::ColourGradient (gold, r.getX(), 0, juce::Colour (0xffe0663a), r.getRight(), 0, false));
                g.fillRoundedRectangle (r.withWidth (juce::jmax (3.0f, r.getWidth() * v)), 3.0f);
            }
            g.setColour (steel.withAlpha (active ? 0.85f : 0.35f));
            g.setFont (lnf.labelFont (10.5f, 0.15f));
            g.drawText (label, r.withWidth (26.0f).translated (-30.0f, 0), juce::Justification::centredRight);
            g.drawText (active ? juce::String (db, 1) + " dB" : juce::String ("AUS"), r.withX (r.getRight() + 6.0f).withWidth (56.0f), juce::Justification::centredLeft);
        };

        for (int k = 0; k < 4; ++k)
        {
            const auto gr = grGroups[(size_t) k].toFloat();
            g.setColour (gold.withAlpha (on[k] ? 0.9f : 0.4f));
            g.setFont (lnf.labelFont (12.0f, 0.25f));
            g.drawText (names[k], gr.withHeight (16.0f), juce::Justification::centredLeft);
            const float bx = gr.getX() + 34.0f, bw = gr.getWidth() - (k < 3 ? 160.0f : 100.0f);
            if (k == 2)
            {
                const float h3 = 12.0f;
                bar ({ bx, gr.getY() + 22.0f, bw, h3 }, shownGr.trioLow, on[k], "T");
                bar ({ bx, gr.getY() + 38.0f, bw, h3 }, shownGr.trioMid, on[k], "M");
                bar ({ bx, gr.getY() + 54.0f, bw, h3 }, shownGr.trioHigh, on[k], "H");
            }
            else
            {
                const float v = k == 0 ? shownGr.opto : k == 1 ? shownGr.bus : shownGr.limit;
                bar ({ bx, gr.getY() + 30.0f, bw, 22.0f }, v, on[k], "GR");
            }
            if (k < 3)
            {
                const auto mb = mixKnobs[(size_t) k].getBounds().toFloat();
                g.setColour (steel.withAlpha (0.7f));
                g.setFont (lnf.labelFont (10.0f, 0.2f));
                g.drawText ("MIX " + juce::String (juce::roundToInt (mixKnobs[(size_t) k].getValue())) + " %",
                            mb.withY (mb.getBottom() - 2.0f).withHeight (12.0f).expanded (16.0f, 0), juce::Justification::centred);
            }
        }
    }

    // Rahmen um den Modulbereich
    const auto area = contentArea();
    const auto ma = area.toFloat().expanded (6.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (ma.translated (0, 2.0f), 10.0f);
    g.setGradientFill (juce::ColourGradient (steel.brighter (0.1f), 0, ma.getY(), steel.darker (0.8f), 0, ma.getBottom(), false));
    g.drawRoundedRectangle (ma, 10.0f, 2.0f);
    g.setColour (juce::Colour (0xff0c0d0f));
    g.fillRoundedRectangle (area.toFloat(), 6.0f);
}

void MasterAudioProcessorEditor::resized()
{
    vuRight.setBounds (W - 24 - 150, 4, 150, 86);
    vuLeft.setBounds (W - 24 - 150 - 10 - 150, 4, 150, 86);
    outSlider.setBounds (W - 24 - 320 - 86, 10, 74, 70);
    rackButton.setBounds (282, 40, 56, 30);
    singleButton.setBounds (340, 40, 66, 30);
    programBox.setBounds (420, 40, 212, 30);
    compareButton.setBounds (646, 40, 160, 30);
    refButton.setBounds (814, 40, 104, 30);
    layoutTiles (shownOrder);

    overview = { 24, 190, W - 48, 78 };
    const int gw = (overview.getWidth() - 24 - 3 * 18) / 4;
    for (int k = 0; k < 4; ++k)
        grGroups[(size_t) k] = { overview.getX() + 12 + k * (gw + 18), overview.getY() + 6, gw, overview.getHeight() - 12 };
    for (int k = 0; k < 3; ++k)
    {
        const auto gr = grGroups[(size_t) k];
        mixKnobs[(size_t) k].setBounds (gr.getRight() - 64, gr.getY() + 2, 52, 52);
    }

    modulePresets.setBounds (16, 278, W - 32, kb::PresetBar::height);
    moduleArea = { 16, 278 + kb::PresetBar::height + 10, W - 32, H - 278 - kb::PresetBar::height - 10 - 14 };
    rackArea = { 16, 200, W - 32, H - 200 - 14 };
    rackView.setBounds (rackArea);
    renderTolex();
    layoutModuleEditor();
}
