#include "MasterRack.h"

#include "../Modules/Pult/PluginProcessor.h"
#include "../Modules/Trio/PluginProcessor.h"
#include "../Modules/Weite/PluginProcessor.h"
#include "../Modules/Limit/PluginProcessor.h"
#include "../Modules/Samt/PluginProcessor.h"
#include "../Modules/Lautheit/PluginProcessor.h"
#include "../Modules/Referenz/PluginProcessor.h"

using MP = MasterAudioProcessor;

namespace
{
juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }
juce::String minusText (float v, int decimals)
{
    const auto t = juce::String (std::abs (v), decimals).replaceCharacter ('.', ',');
    return (v < 0.0f && t.containsAnyOf ("123456789") ? u8 ("\xe2\x88\x92") : juce::String()) + t;
}
juce::String lufs (float v) { return v < -99.0f ? u8 ("\xe2\x80\x93") : minusText (v, 1); }
}

std::vector<int> MasterRackModel::order() const
{
    const auto o = proc.getOrder();
    std::vector<int> v (o.begin(), o.end());
    v.push_back (MP::lautheit);
    v.push_back (MP::referenz);
    return v;
}

const std::vector<kb::RackControl>& MasterRackModel::controls (int item)
{
    static const std::vector<kb::RackControl> c[MP::numItems] = {
        /* pult     */ { { "lf", "TIEFEN", "", "", 86 }, { "lboost", "ANHEBEN" }, { "latten", "ABSENKEN" }, { "hf", "H\xc3\x96HEN", "", "", 86 }, { "bw", "BANDBREITE" }, { "hboost", "ANHEBEN" },
                         { "haf", "ABSENKEN AB", "", "", 86 }, { "hatten", "ABSENKEN" }, { "tube", "R\xc3\x96HRE" }, { "output", "PEGEL" } },
        /* opto     */ { { "pr", "PEAK REDUCTION" }, { "gain", "GAIN" }, { "emphasis", "EMPHASIS" }, { "mix", "MIX" }, { "limit", "ARBEITSWEISE", "LIMIT", "COMPRESS" }, { "tube", "R\xc3\x96HRE" } },
        /* bus      */ { { "threshold", "THRESHOLD" }, { "ratio", "RATIO", "", "", 96 }, { "attack", "ATTACK", "", "", 104 }, { "release", "RELEASE", "", "", 104 }, { "scfilter", "SC-FILTER", "", "", 104 },
                         { "makeup", "MAKEUP" }, { "mix", "MIX" } },
        /* trio     */ { { "thr1", "TIEFEN AB" }, { "thr2", "MITTEN AB" }, { "thr3", "H\xc3\x96HEN AB" }, { "gain1", "TIEFEN GAIN" }, { "gain2", "MITTEN GAIN" }, { "gain3", "H\xc3\x96HEN GAIN" },
                         { "x1", "TIEF/MITTE" }, { "x2", "MITTE/HOCH" }, { "mix", "MIX" }, { "output", "AUSGANG" } },
        /* weite    */ { { "width", "BREITE" }, { "monobass", "BASS MONO" }, { "monofreq", "MONO BIS" }, { "balance", "BALANCE" }, { "output", "AUSGANG" }, { "monitor", "ABH\xc3\x96REN" } },
        /* limit    */ { { "drive", "GAIN" }, { "ceiling", "CEILING" }, { "release", "RELEASE" }, { "clip", "CLIP" }, { "link", "STEREO-LINK" }, { "autorel", "AUTO-RELEASE" }, { "match", "GLEICH LAUT" } },
        /* samt     */ { { "amount", "ST\xc3\x84RKE" }, { "sharp", "FEINHEIT" }, { "lo", "VON" }, { "hi", "BIS" }, { "speed", "TEMPO" }, { "max", "H\xc3\x96" "CHSTENS" }, { "mix", "MIX" }, { "delta", "ABH\xc3\x96REN", "DIFFERENZ", "NORMAL", 124 } },
        /* lautheit */ { { "target", "ZIEL", "", "", 210 }, { "transport", "MESSEN", "BEI PLAY", "IMMER", 124 } },
        /* referenz */ { { "ref", "H\xc3\x96REN", "REFERENZ", "MIX", 124 }, { "slot", "SONG", "", "", 74 }, { "band", "VERGLEICH" }, { "match", "GLEICH LAUT" }, { "sync", "MITLAUFEN" }, { "trim", "REF.-PEGEL" } },
    };
    return c[(size_t) item];
}

std::array<juce::String, 2> MasterRackModel::info (int item)
{
    if (item == MP::referenz)
        if (auto* r = dynamic_cast<ReferenzAudioProcessor*> (&module (item)))
        {
            const int slot = juce::roundToInt (r->apvts.getRawParameterValue ("slot")->load());
            const auto d = r->getSlot (slot);
            return { juce::String::charToString ((juce::juce_wchar) ('A' + slot)) + "  " + (d != nullptr ? d->name : u8 ("kein Song geladen")), {} };
        }
    return {};
}

std::vector<float> MasterRackModel::reductions (int item)
{
    const auto r = proc.getReductions();
    switch (item)
    {
        case MP::opto:  return { r.opto };
        case MP::bus:   return { r.bus };
        case MP::trio:  return { r.trioLow, r.trioMid, r.trioHigh };
        case MP::limit: return { r.limit };
        case MP::samt:
            if (auto* s = dynamic_cast<SamtAudioProcessor*> (&module (item))) return { s->reductionDb.load() };
            return {};
        default:        return {};
    }
}

bool MasterRackModel::controlState (int item, const juce::String& id, juce::String& label)
{
    auto* m = &module (item);
    if (auto* p = dynamic_cast<PultAudioProcessor*> (m))
    {
        // Im Mitte/Seite-Betrieb zeigt der Streifen den Satz für die Mitte (Seite: Modul groß öffnen)
        if (p->isMidSide() && id != "tube" && id != "output") label << " (M)";
    }
    else if (auto* w = dynamic_cast<WeiteAudioProcessor*> (m))
    {
        if (id == "monofreq") return w->apvts.getRawParameterValue ("monobass")->load() > 0.5f;
    }
    else if (auto* l = dynamic_cast<LimitAudioProcessor*> (m))
    {
        if (id == "release") return l->apvts.getRawParameterValue ("autorel")->load() < 0.5f;
    }
    else if (auto* t = dynamic_cast<TrioAudioProcessor*> (m))
    {
        const int band = id.getLastCharacter() - '1';
        if ((id.startsWith ("thr") || id.startsWith ("gain")) && juce::isPositiveAndBelow (band, 3))
            return t->apvts.getRawParameterValue (TrioAudioProcessor::bid ("byp", band))->load() < 0.5f;
    }
    return true;
}

juce::String MasterRackModel::dimmedText (int item, const juce::String& id)
{
    if (item == MP::limit && id == "release") return "AUTO";
    if (item == MP::weite || item == MP::trio) return "AUS";
    return {};
}

void MasterRackModel::curves (int item, const std::vector<double>& freqs, std::vector<std::vector<float>>& db)
{
    auto* p = dynamic_cast<PultAudioProcessor*> (&module (item));
    if (p == nullptr) return;
    const double sr = p->getSampleRateSafe() > 0 ? p->getSampleRateSafe() : 48000.0;
    for (int set = 0; set < (p->isMidSide() ? 2 : 1); ++set)
    {
        const auto sec = pult::design (p->readSettings (set), sr);
        std::vector<float> v;
        for (double f : freqs) v.push_back ((float) pult::magnitudeDb (sec, juce::jmin (f, 0.49 * sr), sr));
        db.push_back (std::move (v));
    }
}

double MasterRackModel::stateHash (int item)
{
    double h = 1.0;
    for (auto* q : module (item).getParameters())
        h = h * 1.0009 + 17.0 * q->getValue();
    return h;
}

std::vector<std::pair<juce::String, juce::String>> MasterRackModel::readouts (int item)
{
    if (auto* l = dynamic_cast<LautheitAudioProcessor*> (&module (item)))
    {
        const float tp = l->truePeakMax.load();
        return { { "INTEGRIERT LUFS", lufs (l->integrated.load()) }, { "KURZZEIT LUFS", lufs (l->shortTerm.load()) }, { "MOMENTAN LUFS", lufs (l->momentary.load()) },
                 { "DYNAMIK LU", minusText (l->lra.load(), 1) }, { "TRUE PEAK DB", tp > 1.0e-5f ? minusText (juce::Decibels::gainToDecibels (tp), 1) : u8 ("\xe2\x80\x93") } };
    }
    if (auto* r = dynamic_cast<ReferenzAudioProcessor*> (&module (item)))
        return { { "MIX LUFS", lufs (r->mixLufs.load()) }, { "REFERENZ LUFS", lufs (r->refLufs.load()) } };
    if (auto* w = dynamic_cast<WeiteAudioProcessor*> (&module (item)))
        return { { "KORRELATION", (w->correlation.load() > 0.004f ? "+" : "") + minusText (w->correlation.load(), 2) } };
    return {};
}
