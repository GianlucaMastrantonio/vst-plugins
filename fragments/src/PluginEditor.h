#pragma once

#include "PluginProcessor.h"

#include <map>
#include <set>

class FrammentiEditor;

// Forma d'onda con gli slice come barre (sovrapposti su file diverse).
class WaveView : public juce::Component, private juce::Timer
{
public:
    explicit WaveView (FrammentiEditor& e);
    void paint (juce::Graphics&) override;
    void resized() override { peaksValid = false; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void resetView();
    void showRow (int row);

private:
    void timerCallback() override;
    double xToMs (float x) const;
    float msToX (double ms) const;
    juce::Rectangle<float> waveArea() const;
    juce::Rectangle<float> barRect (int row) const;
    void layoutLanes();
    int hitBar (juce::Point<float> p, int& edge) const;   // edge: -1 inizio, +1 fine, 0 dentro

    FrammentiEditor& ed;
    double viewStartMs = 0.0, viewEndMs = 1000.0;
    std::vector<int> lane;          // fila di ogni riga
    int numLanes = 1;
    std::vector<std::pair<float, float>> peaks;
    bool peaksValid = false;
    double peaksStart = -1, peaksEnd = -1;
    const void* peaksSample = nullptr;
    // trascinamento di un bordo
    int dragRow = -1, dragEdge = 0;
    double dragMs = 0.0;
    juce::String cursorSig;
};

class FrammentiEditor : public juce::AudioProcessorEditor,
                        public juce::FileDragAndDropTarget,
                        private juce::TableListBoxModel,
                        private juce::Timer
{
public:
    explicit FrammentiEditor (FrammentiProcessor&);
    ~FrammentiEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

    std::unique_ptr<juce::LookAndFeel> lookFeel;   // prima dei componenti: si distrugge dopo di loro

    // per la forma d'onda
    FrammentiProcessor& proc;
    std::set<int> selectedUids() const;
    int rowOfUid (int uid) const;
    void selectRow (int row, bool add);
    void addSliceAt (double ms);
    void setEdge (int row, int edge, double ms);
    void status (const juce::String& text, bool error);

    // per le celle
    juce::String cellText (int row, int col) const;
    void commitCell (int row, int col, const juce::String& text);
    bool cellError (int row, int col, juce::String& typed) const;
    void setChoice (int row, int col, int index);
    juce::TableListBox table;

private:
    int getNumRows() override;
    void paintRowBackground (juce::Graphics&, int row, int w, int h, bool selected) override;
    void paintCell (juce::Graphics&, int, int, int, int, bool) override {}
    juce::Component* refreshComponentForCell (int row, int col, bool selected, juce::Component* existing) override;
    void selectedRowsChanged (int lastRow) override;
    void deleteKeyPressed (int) override { deleteSelected(); }
    void timerCallback() override;

    void refreshAll();
    void deleteSelected();
    void loadChosen (const juce::File& f);

    juce::TextButton loadButton { juce::String::fromUTF8 ("load") };
    juce::TextButton proposeButton { juce::String::fromUTF8 ("propose slices") };
    juce::Slider sensitivity;
    juce::Label sensLabel;
    juce::TextButton addButton { juce::String::fromUTF8 ("add") };
    juce::TextButton deleteButton { juce::String::fromUTF8 ("delete selected") };
    juce::TextButton undoButton { juce::String::fromUTF8 ("undo") };
    juce::Slider volume;
    juce::Label volumeLabel;
    juce::Label presetLabel;
    juce::ComboBox presetBox;
    int shownPreset = -1;            // presetCounter gia' mostrato
    void choosePreset (int index);
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> volumeAttachment;
    WaveView wave;
    juce::Label statusLine, reminder;
    std::unique_ptr<juce::FileChooser> chooser;

    std::map<std::pair<int, int>, std::pair<juce::String, juce::String>> errors;   // (uid, colonna) -> (scritto, motivo)
    int lastNumRows = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FrammentiEditor)
};
