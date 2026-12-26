// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2021 Jesse Chappell


#pragma once

#include "JuceHeader.h"

#include "PluginProcessor.h"
#include "CustomLookAndFeel.h"
#include "SonoChoiceButton.h"
#include "GenericItemChooser.h"


// Gives JUCE's audio device form the same left-aligned label column as the Export panel.
class AudioFormLookAndFeel : public CustomLookAndFeel
{
public:
    BorderSize<int> getLabelBorderSize(Label& label) override
    {
        if (!isFormLabel(label))
            return CustomLookAndFeel::getLabelBorderSize(label);
        return { 1, 0, 1, 10000 }; // JUCE limits the width to the space left of the control: fills the whole column
    }

    void drawLabel(Graphics& g, Label& label) override
    {
        if (!isFormLabel(label)) {
            CustomLookAndFeel::drawLabel(g, label);
            return;
        }
        g.setColour(label.findColour(Label::textColourId).withMultipliedAlpha(label.isEnabled() ? 1.0f : 0.5f));
        g.setFont(getLabelFont(label));
        g.drawFittedText(label.getText().trimCharactersAtEnd(":"), label.getLocalBounds().withTrimmedLeft(4).withTrimmedRight(4),
                         Justification::centredLeft, 1, label.getMinimumHorizontalScale());
    }

private:
    static bool isFormLabel(const Label& label) { return label.isAttachedOnLeft() && label.getAttachedComponent() != nullptr; }
};


class OptionsView :
public Component,
public Button::Listener,
public SonoChoiceButton::Listener,
public GenericItemChooser::Listener,
public TextEditor::Listener,
public MultiTimer,
public ChangeListener
{
public:
    OptionsView(PaulstretchpluginAudioProcessor& proc, std::function<AudioDeviceManager*()> getaudiodevicemanager);
    virtual ~OptionsView();


    class Listener {
    public:
        virtual ~Listener() {}
        virtual void optionsChanged(OptionsView *comp) {}
    };

    void addListener(Listener * listener) { listeners.add(listener); }
    void removeListener(Listener * listener) { listeners.remove(listener); }

    void timerCallback(int timerid) override;
    void changeListenerCallback(ChangeBroadcaster* source) override; // audio device setup changed (standalone)

    void buttonClicked (Button* buttonThatWasClicked) override;

    void choiceButtonSelected(SonoChoiceButton *comp, int index, int ident) override;


    void textEditorReturnKeyPressed (TextEditor&) override;
    void textEditorEscapeKeyPressed (TextEditor&) override;
    void textEditorTextChanged (TextEditor&) override;
    void textEditorFocusLost (TextEditor&) override;

    juce::Rectangle<int> getMinimumContentBounds() const;
    juce::Rectangle<int> getPreferredContentBounds() const;

    void grabInitialFocus();

    void updateState(bool ignorecheck=false);

    void paint(Graphics & g) override;
    void resized() override;

    void showPopTip(const String & message, int timeoutMs, Component * target, int maxwidth=100);

    void optionsTabChanged (int newCurrentTabIndex);

    void showAudioTab();
    void showOptionsTab();
    void showAboutTab();

    void showWarnings();


    std::function<AudioDeviceManager*()> getAudioDeviceManager; // = []() { return 0; };
    std::function<void()> updateSliderSnap; // = []() { return 0; };
    std::function<void()> updateKeybindings; // = []() { return 0; };
    std::function<void()> saveSettingsIfNeeded; // = []() { return 0; };


protected:


    void configEditor(TextEditor *editor, bool passwd = false);
    void configLabel(Label *label, bool val=false);
    void configLevelSlider(Slider *);

    void chooseRecDirBrowser();
    void createAbout();


    PaulstretchpluginAudioProcessor& processor;

    CustomBigTextLookAndFeel smallLNF;
    CustomBigTextLookAndFeel sonoSliderLNF;
    AudioFormLookAndFeel audioFormLNF;

    static constexpr int formInset = 12;       // space between the tab frame and the content
    static constexpr int formLabelWidth = 152; // label column, the same in AUDIO and OPTIONS


    ListenerList<Listener> listeners;

    std::unique_ptr<AudioDeviceSelectorComponent> mAudioDeviceSelector;
    std::unique_ptr<Viewport> mAudioOptionsViewport;
#if JUCE_WINDOWS
    struct WindowsAudioPanel : Component
    {
        explicit WindowsAudioPanel(Viewport& viewport) : deviceViewport(viewport)
        {
            addAndMakeVisible(followOutput);
            addAndMakeVisible(deviceViewport);
        }

        void resized() override
        {
            auto bounds = getLocalBounds();
            bounds.removeFromTop(8);
            bounds.removeFromLeft(formInset);
            followOutput.setBounds(bounds.removeFromTop(30));
            deviceViewport.setBounds(bounds);
        }

        Viewport& deviceViewport;
        ToggleButton followOutput { "Follow Windows output" };
    };
    std::unique_ptr<WindowsAudioPanel> mWindowsAudioPanel;
#endif
    std::unique_ptr<Viewport> mOtherOptionsViewport;
    std::unique_ptr<Viewport> mRecordOptionsViewport;


    std::unique_ptr<Component> mOptionsComponent;
    std::unique_ptr<Viewport> mAboutViewport;
    std::unique_ptr<Label> mAboutLabel;

    Label mPlaybackHeading, mCaptureHeading, mRecordingHeading, mInterfaceHeading;

    int minOptionsHeight = 0;
    int minRecOptionsHeight = 0;

    uint32 settingsClosedTimestamp = 0;

    std::unique_ptr<FileChooser> mFileChooser;

    std::unique_ptr<SonoChoiceButton> mCaptureBufferChoice;
    std::unique_ptr<Label>  mOptionsCaptureBufferStaticLabel;

    std::unique_ptr<ToggleButton> mOptionsLoadFileWithPluginButton;
    std::unique_ptr<ToggleButton> mOptionsPlayWithTransportButton;
    std::unique_ptr<ToggleButton> mOptionsCaptureWithTransportButton;
    std::unique_ptr<ToggleButton> mOptionsRestorePlayStateButton;
    
    std::unique_ptr<ToggleButton> mOptionsMutePassthroughWhenCaptureButton;
    std::unique_ptr<ToggleButton> mOptionsMuteProcessedWhenCaptureButton;
    std::unique_ptr<ToggleButton> mOptionsSaveCaptureToDiskButton;
    std::unique_ptr<ToggleButton> mOptionsEndRecordingAfterMaxButton;

    std::unique_ptr<ToggleButton> mOptionsSliderSnapToMouseButton;
    std::unique_ptr<TextButton> mOptionsDumpPresetToClipboardButton;
    std::unique_ptr<ToggleButton> mOptionsShowTechnicalInfoButton;
    std::unique_ptr<ToggleButton> mOptionsAllowTinyFFTButton;
    std::unique_ptr<TextButton> mOptionsResetParamsButton;

    std::unique_ptr<SonoChoiceButton> mRecFormatChoice;
    std::unique_ptr<SonoChoiceButton> mRecBitsChoice;
    std::unique_ptr<Label> mRecFormatStaticLabel;
    std::unique_ptr<Label> mRecLocationStaticLabel;
    std::unique_ptr<TextButton> mRecLocationButton;

    // processing channel counts (moved here from the main window), attached to the plugin parameters.
    // Shown at the top of the AUDIO tab in the standalone app, and in OPTIONS when there is no AUDIO tab (plugin).
    struct ChannelsRow : Component
    {
        Label title, inLabel, outLabel;
        Slider inSlider { Slider::IncDecButtons, Slider::TextBoxLeft }, outSlider { Slider::IncDecButtons, Slider::TextBoxLeft };
        std::unique_ptr<SliderParameterAttachment> inAttachment, outAttachment;
        void resized() override
        {
            FlexBox box;
            box.alignItems = FlexBox::AlignItems::center;
            const float h = (float) getHeight();
            box.items.add(FlexItem(140, h, title));
            box.items.add(FlexItem(34, h, inLabel));
            box.items.add(FlexItem(110, h, inSlider).withMargin({ 0, 0, 0, 4 }));
            box.items.add(FlexItem(42, h, outLabel));
            box.items.add(FlexItem(110, h, outSlider).withMargin({ 0, 0, 0, 4 }));
            box.performLayout(getLocalBounds());
        }
    };
    std::unique_ptr<ChannelsRow> mChannelsRow;
    bool mChannelsInAudioTab = false; // true in the standalone app: channels follow the device's active channels instead
    AudioDeviceManager* mWatchedDeviceManager = nullptr;
    void syncProcessingChannelsFromDevice();

    std::unique_ptr<TabbedComponent> mSettingsTab;

    int minHeight = 0;
    int prefHeight = 0;
    bool firsttime = true;

    // keep this down here, so it gets destroyed early
    std::unique_ptr<BubbleMessageComponent> popTip;


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OptionsView)

};
