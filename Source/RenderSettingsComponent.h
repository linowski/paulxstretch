// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2017 Xenakios
// Copyright (C) 2020 Jesse Chappell

#pragma once

#include "../JuceLibraryCode/JuceHeader.h"
class PaulstretchpluginAudioProcessor;

class RenderSettingsComponent  : public Component,
                                 public ComboBox::Listener,
                                 public Button::Listener,
								 public	TextEditor::Listener,
								 private Timer
{
public:
    //==============================================================================
    RenderSettingsComponent (PaulstretchpluginAudioProcessor* mc);
    ~RenderSettingsComponent();
    static File suggestOutputFile(PaulstretchpluginAudioProcessor& processor, bool unique = true);
    const File& getSuggestedOutputFile() const { return m_suggestedOutputFile; }

    void paint (Graphics& g) override;
    void resized() override;
    void comboBoxChanged (ComboBox* comboBoxThatHasChanged) override;
    void buttonClicked (Button* buttonThatWasClicked) override;
	int getPreferredHeight() const;
    int getPreferredWidth() const;
	void textEditorTextChanged(TextEditor& ed) override;
	std::function<void()> onRenderStarted; // when set, called instead of closing a parent CallOutBox
	void setTransparentBackground(bool b) { m_transparentBackground = b; repaint(); }
private:
	bool m_transparentBackground = false;
	Label m_sectionFile, m_sectionFormat, m_sectionLength, m_sectionSource; // muted section headings
	// what will be rendered: the selection or the whole file, and how long the result is
	Label m_labelSource, m_valueSource, m_labelResult, m_valueResult;
	void timerCallback() override { updateSummary(); }
	void updateSummary();
	double getMaxRenderSeconds() const;
	int getNumLoops() const;
	PaulstretchpluginAudioProcessor * m_proc = nullptr;
    Label labelSamplerate;
    ComboBox comboBoxSamplerate;
    Label labelBitDepth;
    ComboBox comboBoxBitDepth;
    TextButton buttonRender;
    Label label3;
    TextEditor numLoopsEditor;
    Label label4;
    TextEditor outfileNameEditor;
    File m_suggestedOutputFile;
    TextButton buttonSelectFile;
	Label m_labelMaxOutDuration;
	TextEditor m_editorMaxOutDuration;
	ToggleButton m_toggleFloatClip;
    ToggleButton m_shareAfterRenderToggle;
    ToggleButton m_normalizeToggle;
    Label m_labelWhat;
    ComboBox m_comboWhat; // what to export
    enum WhatIds { AllRegions = 1, ActiveSelection, WholeFile };
    std::vector<Range<double>> getRangesToExport() const;
    // region mode: one line per output file, with a checkbox to leave it out
    std::vector<Range<double>> m_regions;
    Viewport m_fileListView;
    Component m_fileList;
    OwnedArray<ToggleButton> m_fileToggles;
    static constexpr int fileLineHeight = 26, maxFileLines = 6;
    bool isRegionMode() const { return m_comboWhat.getSelectedId() == AllRegions; }
    Label m_fileHint; // the names the files will really get
    File m_plainOutputFile; // the suggested file without a " (2)" to make it unique
    File getOutputFile() const; // from the text field, with the .wav extension; File() when there is no full path
    void updateFileHint();
    StringArray m_fileNames; // region mode: the real name of each file
    String m_fileHintKey;
    int m_fileHintAge = 0;
	static constexpr auto ID_lastrenderpath = "lastrenderpath";
    static constexpr auto ID_lastrendernormalize = "lastrendernormalize";
    String ID_lastrendershare{ "lastrendershare" };
    int prefHeight = 400;
    int prefWidth = 480;
    std::unique_ptr<FileChooser> m_filechooser;
    bool pendingRender = false;
	//==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RenderSettingsComponent)
};
