#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "MasterProcessor.h"
#include "VintageUI.h"
#include "PresetBar.h"
#include "RackStyle.h"
#include "MasterRack.h"

class MasterAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ComponentListener
{
public:
    explicit MasterAudioProcessorEditor (MasterAudioProcessor&);
    ~MasterAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    struct Tile
    {
        juce::TextButton key;
        juce::ToggleButton power;
        kb::TileMeter meter;             // Leuchtleiste am unteren Rand der Kachel
        std::unique_ptr<ButtonAttachment> attachment;
    };

    void selectModule (int index);
    void layoutModuleEditor();
    void timerCallback() override;
    void componentMovedOrResized (juce::Component&, bool, bool wasResized) override;
    void renderTolex();

    MasterAudioProcessor& proc;
    VintageLookAndFeel lnf;

    using Order = MasterAudioProcessor::Order;
    static constexpr int numItems = MasterAudioProcessor::numItems, numMovable = MasterAudioProcessor::numMovable;
    std::array<Tile, numItems> tiles;
    Order shownOrder {};
    void layoutTiles (const Order& order, int skipItem = -1);
    juce::Rectangle<int> tileBounds (int position) const;

    // Kacheln per Ziehen umstecken
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    int itemForComponent (juce::Component*) const;
    int dragItem = -1, dragGrabX = 0;
    bool dragging = false, suppressClick = false;
    Order dragOrder {};

    // Kopfzeile
    juce::ComboBox programBox;
    juce::TextButton compareButton, refButton;
    std::unique_ptr<ButtonAttachment> compareAttachment, refAttachment;
    juce::Slider outSlider;
    std::unique_ptr<SliderAttachment> outAttachment;
    VuMeter vuLeft { lnf, "L" }, vuRight { lnf, "R" };

    // Übersicht der Kompressoren: Pegelreduktion + Mix (verbunden mit den Modulen)
    std::array<juce::Slider, 3> mixKnobs;
    std::array<std::unique_ptr<SliderAttachment>, 3> mixAttachments;
    MasterAudioProcessor::Reduction shownGr {};
    juce::Rectangle<int> overview;
    std::array<juce::Rectangle<int>, 4> grGroups;

    // Ansicht: RACK (alle aktiven Module als Streifen) oder EINZELN (ein Modul groß)
    juce::TextButton rackButton, singleButton;
    MasterRackModel rackModel { proc };
    kb::RackView rackView { rackModel, lnf, kb::RackTheme::lacquer (rack::lacquer) };
    kb::RackLevels levels { MasterAudioProcessor::numItems };
    bool rackMode = false;
    void setRackMode (bool);
    juce::Rectangle<int> contentArea() const { return rackMode ? rackArea : moduleArea; }

    juce::Component moduleHolder;
    kb::PresetBar modulePresets;
    std::unique_ptr<juce::AudioProcessorEditor> moduleEditor;
    int selected = -1;

    juce::Rectangle<int> moduleArea, rackArea;
    juce::Image tolexImage;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterAudioProcessorEditor)
};
