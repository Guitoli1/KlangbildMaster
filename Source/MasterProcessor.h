#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "LoudnessDsp.h"

// Klangbild Master: die Mastering-Plugins als eine Kette. Pult, Samt, Opto, Bus, Trio, Weite und Limit lassen sich
// per Ziehen umstecken; Lautheit (Messung) und Referenz (A/B) stehen fest am Ende.
// Dazu: Übersicht aller Pegelreduktionen, Vergleich bei gleicher Lautheit und Master-Presets.
class MasterAudioProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    MasterAudioProcessor();
    ~MasterAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    static constexpr int numItems = 9, numMovable = 7;
    enum Item { pult = 0, opto, bus, trio, weite, limit, samt, lautheit, referenz };
    struct ItemInfo { const char* id; const char* title; bool defaultOn; };
    static const std::array<ItemInfo, numItems>& itemInfos();
    using Order = std::array<int, numMovable>;
    static Order defaultOrder() { return { pult, samt, opto, bus, trio, weite, limit }; }
    static juce::String onParamID (int item) { return juce::String ("on_") + itemInfos()[(size_t) item].id; }

    bool isItemOn (int item) const { return onParams[(size_t) item]->load() > 0.5f; }
    juce::AudioProcessor* getItemProcessor (int item) { return fx[(size_t) item].processor.get(); }
    Order getOrder() const;
    void setOrder (const Order&);   // nur Message-Thread

    // Pegelreduktion je Kompressor (dB, positiv) für die Übersicht
    struct Reduction { float opto, bus, trioLow, trioMid, trioHigh, limit; };
    Reduction getReductions() const;

    juce::AudioProcessorValueTreeState apvts;
    // Spitzenpegel am Eingang und hinter jedem Modul für die Anzeigen (Oberfläche holt sie mit exchange ab)
    std::array<std::atomic<float>, numItems> itemPeak {};
    std::atomic<float> inputPeak { 0 };
    std::atomic<float> vuL { 0 }, vuR { 0 }, meterL { 0 }, meterR { 0 };
    std::atomic<float> matchDb { 0 };     // Lautheitsunterschied Kette − Eingang (für den Vergleich)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    static bool isValid (const Order&);

    struct Fx
    {
        std::unique_ptr<juce::AudioProcessor> processor;
        juce::SmoothedValue<float> mix;
    };
    std::array<Fx, numItems> fx;
    std::array<std::atomic<float>*, numItems> onParams {};
    std::atomic<juce::uint32> orderPacked { 0 };
    juce::uint32 activeOrder = 0;
    static juce::uint32 pack (const Order&);
    static Order unpack (juce::uint32);
    void processItem (int item, juce::AudioBuffer<float>&, int n);

    // Vergleich: unbearbeitetes Signal (laufzeitkorrigiert) mit gleicher Lautheit wie die Kette
    juce::AudioBuffer<float> dryDelay;
    int dryWrite = 0;
    loudness::Biquad kInShelf[2], kInHp[2], kOutShelf[2], kOutHp[2];
    double eIn = 0, eOut = 0, eCoef = 0.0001;
    juce::SmoothedValue<float> smCompare, smMatch, smSwap, smOut;
    std::atomic<float>* pCompare = nullptr;
    std::atomic<float>* pOut = nullptr;

    juce::AudioBuffer<float> dry;
    juce::MidiBuffer midi;
    float vuStateL = 0, vuStateR = 0, vuCoef = 0.001f;
    double sr = 48000.0;
    int maxBlock = 512;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterAudioProcessor)
};
