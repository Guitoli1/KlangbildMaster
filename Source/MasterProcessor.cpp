#include "MasterProcessor.h"
#include "MasterEditor.h"
#include "ScaledEditor.h"

#include "../Modules/Pult/PluginProcessor.h"
#include "../Modules/Opto/PluginProcessor.h"
#include "../Modules/Bus/PluginProcessor.h"
#include "../Modules/Trio/PluginProcessor.h"
#include "../Modules/Weite/PluginProcessor.h"
#include "../Modules/Limit/PluginProcessor.h"
#include "../Modules/Samt/PluginProcessor.h"
#include "../Modules/Lautheit/PluginProcessor.h"
#include "../Modules/Referenz/PluginProcessor.h"

namespace
{
juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }

// Ein Master-Preset: welche Module laufen, in welcher Reihenfolge, und welche Einstellung jedes Modul bekommt
// (Programm des Einzel-Plugins plus einzelne Abweichungen).
struct ModuleSetting { int item; int program; std::vector<std::pair<const char*, float>> overrides; };
struct MasterPreset
{
    const char* name;
    std::array<bool, MasterAudioProcessor::numItems> on;     // Reihenfolge wie MasterAudioProcessor::Item
    MasterAudioProcessor::Order order;
    std::vector<ModuleSetting> modules;
};

using M = MasterAudioProcessor;
const std::vector<MasterPreset>& masterPresets()
{
    //                                                       pult  opto   bus   trio  weite limit  samt  laut  ref
    static const std::vector<MasterPreset> p = {
        { "Neutral \xe2\x80\x93 nur messen",                 { false, false, false, false, false, true,  false, true, true }, M::defaultOrder(),
          { { M::limit, 5, {} }, { M::lautheit, 0, {} } } },
        { "Soul \xe2\x80\x93 warm & breit",                  { true,  true,  true,  false, true,  true,  false, true, true }, M::defaultOrder(),
          { { M::pult, 6, {} }, { M::opto, 0, { { "pr", 25 }, { "mix", 60 }, { "emphasis", 0 } } },
            { M::bus, 1, { { "mix", 80 } } }, { M::weite, 2, {} }, { M::limit, 1, {} }, { M::lautheit, 0, {} } } },
        { "Blues \xe2\x80\x93 live & offen",                 { true,  false, true,  false, true,  true,  false, true, true }, M::defaultOrder(),
          { { M::pult, 6, {} }, { M::bus, 1, { { "threshold", -12 }, { "mix", 65 } } }, { M::weite, 1, {} },
            { M::limit, 2, {} }, { M::lautheit, 0, {} } } },
        { "Funk \xe2\x80\x93 dicht & tight",                 { false, true,  true,  true,  true,  true,  false, true, true }, M::defaultOrder(),
          { { M::opto, 0, { { "pr", 35 }, { "mix", 70 } } }, { M::bus, 1, {} }, { M::trio, 1, {} },
            { M::weite, 1, {} }, { M::limit, 1, {} }, { M::lautheit, 0, {} } } },
        { "Drei Kompressoren \xe2\x80\x93 je ein bisschen",  { false, true,  true,  true,  false, true,  false, true, true }, M::defaultOrder(),
          { { M::opto, 0, { { "pr", 20 }, { "mix", 100 } } }, { M::bus, 1, { { "threshold", -10 }, { "ratio", 0 } } },
            { M::trio, 1, { { "mix", 70 } } }, { M::limit, 2, {} }, { M::lautheit, 0, {} } } },
        { "Streaming \xe2\x88\x92" "14 LUFS",                { true,  false, true,  true,  true,  true,  false, true, true }, M::defaultOrder(),
          { { M::pult, 6, {} }, { M::bus, 1, {} }, { M::trio, 1, {} }, { M::weite, 1, {} },
            { M::limit, 1, {} }, { M::lautheit, 0, {} } } },
        { "Demo \xe2\x80\x93 laut",                          { false, false, true,  true,  true,  true,  false, true, true }, M::defaultOrder(),
          { { M::bus, 1, {} }, { M::trio, 1, {} }, { M::weite, 1, {} }, { M::limit, 3, {} }, { M::lautheit, 5, {} } } },
        { "Live-Mitschnitt aufh\xc3\xbc" "bschen",              { true,  true,  false, true,  true,  true,  false, true, true }, { M::pult, M::samt, M::trio, M::opto, M::bus, M::weite, M::limit },
          { { M::pult, 6, {} }, { M::trio, 2, { { "mix", 80 } } }, { M::opto, 0, { { "pr", 30 }, { "mix", 75 } } },
            { M::weite, 1, {} }, { M::limit, 2, {} }, { M::lautheit, 0, {} } } },
        { "Schrille Aufnahme z\xc3\xa4hmen",                  { true,  false, true,  false, false, true,  true,  true, true }, M::defaultOrder(),
          { { M::pult, 6, {} }, { M::samt, 8, { { "amount", 50 }, { "max", 7 } } }, { M::bus, 1, { { "mix", 70 } } },
            { M::limit, 1, {} }, { M::lautheit, 0, {} } } },
    };
    return p;
}
}

const std::array<MasterAudioProcessor::ItemInfo, MasterAudioProcessor::numItems>& MasterAudioProcessor::itemInfos()
{
    static const std::array<ItemInfo, numItems> m = { {
        { "pult",     "PULT",     false },
        { "opto",     "OPTO",     false },
        { "bus",      "BUS",      false },
        { "trio",     "TRIO",     false },
        { "weite",    "WEITE",    false },
        { "limit",    "LIMIT",    true  },
        { "samt",     "SAMT",     false },
        { "lautheit", "LAUTHEIT", true  },
        { "referenz", "REFERENZ", true  },
    } };
    return m;
}

juce::uint32 MasterAudioProcessor::pack (const Order& o)
{
    juce::uint32 v = 0;
    for (int i = 0; i < numMovable; ++i)
        v |= (juce::uint32) (o[(size_t) i] & 15) << (4 * i);
    return v;
}

MasterAudioProcessor::Order MasterAudioProcessor::unpack (juce::uint32 v)
{
    Order o {};
    for (int i = 0; i < numMovable; ++i)
        o[(size_t) i] = (int) ((v >> (4 * i)) & 15);
    return o;
}

bool MasterAudioProcessor::isValid (const Order& o)
{
    std::array<bool, numMovable> seen {};
    for (int v : o)
    {
        if (! juce::isPositiveAndBelow (v, numMovable) || seen[(size_t) v]) return false;
        seen[(size_t) v] = true;
    }
    return true;
}

juce::AudioProcessorValueTreeState::ParameterLayout MasterAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (int i = 0; i < numItems; ++i)
    {
        const juce::String t (itemInfos()[(size_t) i].title);
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { onParamID (i), 1 },
                                                           t.substring (0, 1) + t.substring (1).toLowerCase() + " an", itemInfos()[(size_t) i].defaultOn));
    }
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "compare", 1 }, u8 ("Vergleich (unbearbeitet, gleich laut)"), false));
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "out", 1 }, "Ausgang",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; })));
    return l;
}

MasterAudioProcessor::MasterAudioProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KlangbildMaster", createLayout())
{
    fx[pult].processor     = std::make_unique<PultAudioProcessor>();
    fx[opto].processor     = std::make_unique<OptoAudioProcessor>();
    fx[bus].processor      = std::make_unique<BusAudioProcessor>();
    fx[trio].processor     = std::make_unique<TrioAudioProcessor>();
    fx[weite].processor    = std::make_unique<WeiteAudioProcessor>();
    fx[limit].processor    = std::make_unique<LimitAudioProcessor>();
    fx[samt].processor     = std::make_unique<SamtAudioProcessor>();
    fx[lautheit].processor = std::make_unique<LautheitAudioProcessor>();
    fx[referenz].processor = std::make_unique<ReferenzAudioProcessor>();
    for (auto& f : fx)
        f.processor->setPlayConfigDetails (2, 2, sr, maxBlock);
    for (int i = 0; i < numItems; ++i)
        onParams[(size_t) i] = apvts.getRawParameterValue (onParamID (i));
    pCompare = apvts.getRawParameterValue ("compare");
    pOut = apvts.getRawParameterValue ("out");
    setOrder (defaultOrder());
    activeOrder = orderPacked.load();
    startTimerHz (4);
}

MasterAudioProcessor::~MasterAudioProcessor() { stopTimer(); }

MasterAudioProcessor::Order MasterAudioProcessor::getOrder() const { return unpack (orderPacked.load()); }

void MasterAudioProcessor::setOrder (const Order& o)
{
    if (! isValid (o))
        return;
    orderPacked.store (pack (o));
    juce::String s;
    for (int v : o)
        s << itemInfos()[(size_t) v].id << ",";
    apvts.state.setProperty ("order", s.dropLastCharacters (1), nullptr);
}

MasterAudioProcessor::Reduction MasterAudioProcessor::getReductions() const
{
    Reduction r {};
    auto on = [this] (int i) { return isItemOn (i); };
    if (auto* p = dynamic_cast<OptoAudioProcessor*> (fx[opto].processor.get()); p && on (opto))   r.opto = p->grDb.load();
    if (auto* p = dynamic_cast<BusAudioProcessor*> (fx[bus].processor.get()); p && on (bus))      r.bus = p->grDb.load();
    if (auto* p = dynamic_cast<TrioAudioProcessor*> (fx[trio].processor.get()); p && on (trio))
    {
        r.trioLow = p->grDb[0].load(); r.trioMid = p->grDb[1].load(); r.trioHigh = p->grDb[2].load();
    }
    if (auto* p = dynamic_cast<LimitAudioProcessor*> (fx[limit].processor.get()); p && on (limit)) r.limit = p->grDb.load();
    return r;
}

//==============================================================================
int MasterAudioProcessor::getNumPrograms() { return (int) masterPresets().size(); }

const juce::String MasterAudioProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, getNumPrograms()) ? u8 (masterPresets()[(size_t) i].name) : juce::String();
}

void MasterAudioProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms()))
        return;
    currentProgram = index;
    const auto& pr = masterPresets()[(size_t) index];
    for (int i = 0; i < numItems; ++i)
        if (auto* rp = apvts.getParameter (onParamID (i)))
            rp->setValueNotifyingHost (pr.on[(size_t) i] ? 1.0f : 0.0f);
    setOrder (pr.order);
    for (const auto& m : pr.modules)
    {
        auto* p = fx[(size_t) m.item].processor.get();
        p->setCurrentProgram (m.program);
        for (auto& [id, v] : m.overrides)
            for (auto* param : p->getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param); rp != nullptr && rp->getParameterID() == id)
                    rp->setValueNotifyingHost (rp->convertTo0to1 (v));
    }
}

//==============================================================================
bool MasterAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void MasterAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = juce::jmax (32, samplesPerBlock);
    dry.setSize (2, maxBlock);
    for (int i = 0; i < numItems; ++i)
    {
        auto& f = fx[(size_t) i];
        f.processor->setPlayConfigDetails (2, 2, sr, maxBlock);
        f.processor->prepareToPlay (sr, maxBlock);
        f.mix.reset (sr, 0.02);
        f.mix.setCurrentAndTargetValue (isItemOn (i) ? 1.0f : 0.0f);
    }
    activeOrder = orderPacked.load();
    dryDelay.setSize (2, 1 << 16);
    dryDelay.clear();
    dryWrite = 0;
    for (int c = 0; c < 2; ++c)
    {
        loudness::makeKFilter (sr, kInShelf[c], kInHp[c]);
        loudness::makeKFilter (sr, kOutShelf[c], kOutHp[c]);
        kInShelf[c].reset(); kInHp[c].reset(); kOutShelf[c].reset(); kOutHp[c].reset();
    }
    eIn = eOut = 0;
    eCoef = 1.0 - std::exp (-1.0 / (3.0 * sr));    // ca. 3 s Mittelung
    smCompare.reset (sr, 0.03); smCompare.setCurrentAndTargetValue (pCompare->load() > 0.5f ? 1.0f : 0.0f);
    smMatch.reset (sr, 0.2);    smMatch.setCurrentAndTargetValue (1.0f);
    smSwap.reset (sr, 0.008);   smSwap.setCurrentAndTargetValue (1.0f);
    smOut.reset (sr, 0.03);     smOut.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    vuCoef = (float) (1.0 - std::exp (-1.0 / (0.01 * sr)));
    vuStateL = vuStateR = 0;
    timerCallback();
}

void MasterAudioProcessor::releaseResources()
{
    for (auto& f : fx)
        f.processor->releaseResources();
}

void MasterAudioProcessor::timerCallback()
{
    int latency = 0;
    for (int i = 0; i < numItems; ++i)
        if (isItemOn (i))
            latency += fx[(size_t) i].processor->getLatencySamples();
    if (latency != getLatencySamples())
        setLatencySamples (latency);
}

void MasterAudioProcessor::processItem (int item, juce::AudioBuffer<float>& stereo, int n)
{
    auto& f = fx[(size_t) item];
    f.processor->setPlayHead (getPlayHead());
    f.mix.setTargetValue (isItemOn (item) ? 1.0f : 0.0f);
    if (! f.mix.isSmoothing())
    {
        if (f.mix.getCurrentValue() < 0.5f)
            return;
        midi.clear();
        f.processor->processBlock (stereo, midi);
        return;
    }
    for (int ch = 0; ch < 2; ++ch)
        dry.copyFrom (ch, 0, stereo, ch, 0, n);
    midi.clear();
    f.processor->processBlock (stereo, midi);
    for (int i = 0; i < n; ++i)
    {
        const float g = f.mix.getNextValue();
        for (int ch = 0; ch < 2; ++ch)
        {
            float* d = stereo.getWritePointer (ch);
            const float x = dry.getSample (ch, i);
            d[i] = x + g * (d[i] - x);
        }
    }
}

void MasterAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || getTotalNumInputChannels() == 0)
        return;
    if (getTotalNumInputChannels() == 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);
    juce::AudioBuffer<float> stereo (buffer.getArrayOfWritePointers(), 2, n);
    if (dry.getNumSamples() < n)
        dry.setSize (2, n, false, false, true);

    // Eingang merken (für den Vergleich) und seine Lautheit messen
    const int dsize = dryDelay.getNumSamples();
    const bool comparing = pCompare->load() > 0.5f;
    {
        int w = dryWrite;
        for (int i = 0; i < n; ++i)
        {
            double e = 0;
            for (int c = 0; c < 2; ++c)
            {
                const float x = stereo.getSample (c, i);
                dryDelay.setSample (c, w, x);
                const double k = kInHp[c].process (kInShelf[c].process (x));
                e += k * k;
            }
            if (! comparing) eIn += (e - eIn) * eCoef;
            w = (w + 1) & (dsize - 1);
        }
    }

    // Reihenfolge umstecken: kurz ausblenden, umschalten, einblenden
    const auto wantOrder = orderPacked.load();
    if (wantOrder != activeOrder)
    {
        if (! smSwap.isSmoothing() && smSwap.getCurrentValue() <= 0.0f) { activeOrder = wantOrder; smSwap.setTargetValue (1.0f); }
        else smSwap.setTargetValue (0.0f);
    }
    else
        smSwap.setTargetValue (1.0f);

    auto notePeak = [&stereo, n] (std::atomic<float>& target)
    {
        target.store (juce::jmax (target.load (std::memory_order_relaxed), stereo.getMagnitude (0, n)), std::memory_order_relaxed);
    };
    notePeak (inputPeak);
    int chainLatency = 0;
    for (int item : unpack (activeOrder))
    {
        processItem (item, stereo, n);
        if (isItemOn (item)) notePeak (itemPeak[(size_t) item]);
        if (isItemOn (item)) chainLatency += fx[(size_t) item].processor->getLatencySamples();
    }

    // Lautheit nach der Kette (vor Vergleich, Messung und Referenz)
    for (int i = 0; i < n; ++i)
    {
        double e = 0;
        for (int c = 0; c < 2; ++c)
        {
            const double k = kOutHp[c].process (kOutShelf[c].process (stereo.getSample (c, i)));
            e += k * k;
        }
        if (! comparing) eOut += (e - eOut) * eCoef;
    }
    const float diffDb = (eIn > 1e-9 && eOut > 1e-9) ? (float) (10.0 * std::log10 (eOut / eIn)) : 0.0f;
    if (! comparing) matchDb.store (juce::jlimit (-24.0f, 24.0f, diffDb));

    // Vergleich: Eingang um die Laufzeit der Kette verzögert, auf gleiche Lautheit gebracht
    smCompare.setTargetValue (comparing ? 1.0f : 0.0f);
    smMatch.setTargetValue (juce::Decibels::decibelsToGain (matchDb.load()));
    smOut.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    const int delay = juce::jlimit (0, dsize - n - 1, chainLatency);
    for (int i = 0; i < n; ++i)
    {
        const float cmp = smCompare.getNextValue(), mg = smMatch.getNextValue();
        const float g = smOut.getNextValue() * smSwap.getNextValue();
        const int r = (dryWrite + i - delay + dsize) & (dsize - 1);
        for (int c = 0; c < 2; ++c)
        {
            float* d = stereo.getWritePointer (c);
            float y = d[i];
            if (cmp > 0.0f)
                y += cmp * (dryDelay.getSample (c, r) * mg - y);
            d[i] = y * g;
        }
    }
    dryWrite = (dryWrite + n) & (dsize - 1);

    // feste Enden: Lautheit misst, Referenz schaltet auf Wunsch zum Referenzsong
    for (int item : { (int) lautheit, (int) referenz })
    {
        processItem (item, stereo, n);
        if (isItemOn (item)) notePeak (itemPeak[(size_t) item]);
    }

    float pkL = 0, pkR = 0;
    const float* L = stereo.getReadPointer (0);
    const float* R = stereo.getReadPointer (1);
    for (int i = 0; i < n; ++i)
    {
        vuStateL += (std::abs (L[i]) - vuStateL) * vuCoef;
        vuStateR += (std::abs (R[i]) - vuStateR) * vuCoef;
        pkL = juce::jmax (pkL, std::abs (L[i]));
        pkR = juce::jmax (pkR, std::abs (R[i]));
    }
    vuL.store (vuStateL); vuR.store (vuStateR);
    meterL.store (juce::jmax (pkL, meterL.load())); meterR.store (juce::jmax (pkR, meterR.load()));
}

//==============================================================================
void MasterAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::XmlElement root ("KlangbildMasterState");
    root.setAttribute ("version", 1);
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto params = state.createXml())
        root.addChildElement (params.release());
    for (int i = 0; i < numItems; ++i)
    {
        juce::MemoryBlock mb;
        fx[(size_t) i].processor->getStateInformation (mb);
        auto* e = root.createNewChildElement ("Module");
        e->setAttribute ("id", itemInfos()[(size_t) i].id);
        e->addTextElement (mb.toBase64Encoding());
    }
    copyXmlToBinary (root, destData);
}

void MasterAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto root = getXmlFromBinary (data, sizeInBytes);
    if (root == nullptr || ! root->hasTagName ("KlangbildMasterState"))
        return;
    Order order = defaultOrder();
    if (auto* params = root->getChildByName (apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml (*params);
        currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
        auto ids = juce::StringArray::fromTokens (tree.getProperty ("order").toString(), ",", "");
        if (ids.size() == numMovable - 1 && ! ids.contains ("samt"))
            ids.insert (juce::jmax (0, ids.indexOf ("pult") + 1), "samt");      // Projekt aus der Zeit vor Samt
        if (ids.size() == numMovable)
        {
            Order o {};
            for (int i = 0; i < numMovable; ++i)
            {
                o[(size_t) i] = -1;
                for (int k = 0; k < numMovable; ++k)
                    if (ids[i] == itemInfos()[(size_t) k].id) o[(size_t) i] = k;
            }
            if (isValid (o)) order = o;
        }
        apvts.replaceState (tree);
        for (auto* p : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
                rp->setValueNotifyingHost (rp->convertTo0to1 (rp->convertFrom0to1 (rp->getValue())));
    }
    setOrder (order);
    for (auto* e : root->getChildWithTagNameIterator ("Module"))
        for (int i = 0; i < numItems; ++i)
            if (e->getStringAttribute ("id") == itemInfos()[(size_t) i].id)
            {
                juce::MemoryBlock mb;
                if (mb.fromBase64Encoding (e->getAllSubText()) && mb.getSize() > 0)
                    fx[(size_t) i].processor->setStateInformation (mb.getData(), (int) mb.getSize());
            }
}

juce::AudioProcessorEditor* MasterAudioProcessor::createEditor() { return new kb::ScaledEditor (*this, new MasterAudioProcessorEditor (*this)); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MasterAudioProcessor(); }
