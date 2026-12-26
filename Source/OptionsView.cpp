// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2021 Jesse Chappell

#include "OptionsView.h"



class PaulxstretchOptionsTabbedComponent : public TabbedComponent
{
public:
    PaulxstretchOptionsTabbedComponent(TabbedButtonBar::Orientation orientation, OptionsView & editor_) : TabbedComponent(orientation), editor(editor_) {

    }

    void currentTabChanged (int newCurrentTabIndex, const String& newCurrentTabName) override {

        editor.optionsTabChanged(newCurrentTabIndex);
    }

protected:
    OptionsView & editor;

};


enum {
    nameTextColourId = 0x1002830,
    selectedColourId = 0x1002840,
    separatorColourId = 0x1002850,
};




OptionsView::OptionsView(PaulstretchpluginAudioProcessor& proc, std::function<AudioDeviceManager*()> getaudiodevicemanager)
: Component(), getAudioDeviceManager(getaudiodevicemanager), processor(proc), smallLNF(14), sonoSliderLNF(13)
{
    setColour (nameTextColourId, Colour::fromFloatRGBA(1.0f, 1.0f, 1.0f, 0.9f));
    setColour (selectedColourId, Colour::fromFloatRGBA(0.0f, 0.4f, 0.8f, 0.5f));
    setColour (separatorColourId, Colour::fromFloatRGBA(0.3f, 0.3f, 0.3f, 0.3f));

    sonoSliderLNF.textJustification = Justification::centredRight;
    sonoSliderLNF.sliderTextJustification = Justification::centredRight;

    mOptionsComponent = std::make_unique<Component>();

    mSettingsTab = std::make_unique<FramedTabs>(PaulXStretchColours::raised); // the panel it sits in
    mSettingsTab->setTabBarDepth(36);
    mSettingsTab->getTabbedButtonBar().setMinimumTabScaleFactor(0.1f);
    //mSettingsTab->addComponentListener(this);

    
    mOptionsLoadFileWithPluginButton = std::make_unique<ToggleButton>(TRANS("Load file with plugin state"));
    mOptionsLoadFileWithPluginButton->addListener(this);
    mOptionsLoadFileWithPluginButton->onClick = [this] () {
        toggleBool(processor.m_load_file_with_state);
    };
    
    mOptionsPlayWithTransportButton = std::make_unique<ToggleButton>(TRANS("Play when host transport running"));
    mOptionsPlayWithTransportButton->onClick = [this] () {
        toggleBool(processor.m_play_when_host_plays);
    };

    mOptionsCaptureWithTransportButton = std::make_unique<ToggleButton>(TRANS("Capture when host transport running"));
    mOptionsCaptureWithTransportButton->onClick = [this] () {
        toggleBool(processor.m_capture_when_host_plays);
    };

    mOptionsAllowTinyFFTButton = std::make_unique<ToggleButton>(TRANS("Allow very small FFT sizes (gritty)"));
    mOptionsAllowTinyFFTButton->setTooltip(TRANS("Off: FFT size never goes below 2048 samples, which protects against the harsh, buzzy sound of tiny windows. On: the full range, for deliberately gritty textures."));
    mOptionsAllowTinyFFTButton->onClick = [this] () {
        processor.m_allow_tiny_fft = mOptionsAllowTinyFFTButton->getToggleState();
        processor.m_fft_refresh_requested = true;
        processor.setDirty();
    };

    mOptionsRestorePlayStateButton = std::make_unique<ToggleButton>(TRANS("Restore playing state"));
    mOptionsRestorePlayStateButton->onClick = [this] () {
        toggleBool(processor.m_restore_playstate);
    };

    mOptionsMutePassthroughWhenCaptureButton = std::make_unique<ToggleButton>(TRANS("Mute passthrough while capturing"));
    mOptionsMutePassthroughWhenCaptureButton->onClick = [this] () {
        toggleBool(processor.m_mute_while_capturing);
    };

    mOptionsMuteProcessedWhenCaptureButton = std::make_unique<ToggleButton>(TRANS("Mute processed audio output while capturing"));
    mOptionsMuteProcessedWhenCaptureButton->onClick = [this] () {
        toggleBool(processor.m_mute_processed_while_capturing);
    };

    mOptionsSaveCaptureToDiskButton = std::make_unique<ToggleButton>(TRANS("Save captured audio to disk"));
    mOptionsSaveCaptureToDiskButton->onClick = [this] () {
        toggleBool(processor.m_save_captured_audio);
    };

    mOptionsEndRecordingAfterMaxButton = std::make_unique<ToggleButton>(TRANS("End recording after capturing max length"));
    mOptionsEndRecordingAfterMaxButton->onClick = [this] () {
        toggleBool(processor.m_auto_finish_record);
    };

    mOptionsSliderSnapToMouseButton = std::make_unique<ToggleButton>(TRANS("Sliders jump to position"));
    mOptionsSliderSnapToMouseButton->onClick = [this] () {
        toggleBool(processor.m_use_jumpsliders);
        if (updateSliderSnap)
            updateSliderSnap();
    };

    
    mOptionsShowTechnicalInfoButton = std::make_unique<ToggleButton>(TRANS("Show technical info in waveform"));
    mOptionsShowTechnicalInfoButton->onClick = [this] () {
        toggleBool(processor.m_show_technical_info);
    };

    

    mRecFormatChoice = std::make_unique<SonoChoiceButton>();
    mRecFormatChoice->addChoiceListener(this);
    mRecFormatChoice->addItem(TRANS("FLAC"), PaulstretchpluginAudioProcessor::FileFormatFLAC);
    mRecFormatChoice->addItem(TRANS("WAV"), PaulstretchpluginAudioProcessor::FileFormatWAV);
    mRecFormatChoice->addItem(TRANS("OGG"), PaulstretchpluginAudioProcessor::FileFormatOGG);

    mRecBitsChoice = std::make_unique<SonoChoiceButton>();
    mRecBitsChoice->addChoiceListener(this);
    mRecBitsChoice->addItem(TRANS("16 bit"), 16);
    mRecBitsChoice->addItem(TRANS("24 bit"), 24);
    mRecBitsChoice->addItem(TRANS("32 bit"), 32); 


    mRecFormatStaticLabel = std::make_unique<Label>("", TRANS("Recorded file format"));
    configLabel(mRecFormatStaticLabel.get(), false);
    mRecFormatStaticLabel->setJustificationType(Justification::centredLeft);


    mRecLocationStaticLabel = std::make_unique<Label>("", TRANS("Record location"));
    configLabel(mRecLocationStaticLabel.get(), false);
    mRecLocationStaticLabel->setJustificationType(Justification::centredLeft);

    mRecLocationButton = std::make_unique<TextButton>("fileloc");
    mRecLocationButton->setButtonText("");
    mRecLocationButton->setLookAndFeel(&smallLNF);
    mRecLocationButton->addListener(this);

    // processing channels: how many channels the stretch engine reads (live input / capture) and produces.
    // These are plugin parameters (saved with the project), separate from the audio device's channels.
    mChannelsRow = std::make_unique<ChannelsRow>();
    {
        auto& row = *mChannelsRow;
        row.title.setText(TRANS("Processing channels"), dontSendNotification);
        configLabel(&row.title, false);
        row.title.setJustificationType(Justification::centredLeft);
        row.title.setTooltip(TRANS("How many channels the stretch engine reads from live input and produces. Separate from the audio device's active channels."));
        row.inLabel.setText(TRANS("In"), dontSendNotification);
        row.outLabel.setText(TRANS("Out"), dontSendNotification);
        for (auto* l : { &row.inLabel, &row.outLabel }) {
            configLabel(l, false);
            l->setJustificationType(Justification::centredRight);
        }
        for (auto* sl : { &row.inSlider, &row.outSlider }) {
            sl->setTextBoxStyle(Slider::TextBoxLeft, false, 34, 28);
            row.addAndMakeVisible(sl);
        }
        for (auto* c : { (Component*)&row.title, (Component*)&row.inLabel, (Component*)&row.outLabel })
            row.addAndMakeVisible(c);
        row.inAttachment = std::make_unique<SliderParameterAttachment>(*processor.getIntParameter(cpi_num_inchans), row.inSlider);
        row.outAttachment = std::make_unique<SliderParameterAttachment>(*processor.getIntParameter(cpi_num_outchans), row.outSlider);
    }
    mOptionsComponent->addAndMakeVisible(mChannelsRow.get()); // moved to the AUDIO tab below when that tab exists

    mOptionsCaptureBufferStaticLabel = std::make_unique<Label>("", TRANS("Capture buffer length"));
    configLabel(mOptionsCaptureBufferStaticLabel.get(), false);
    mOptionsCaptureBufferStaticLabel->setJustificationType(Justification::centredLeft);

    mCaptureBufferChoice = std::make_unique<SonoChoiceButton>();
    mCaptureBufferChoice->addChoiceListener(this);
    mCaptureBufferChoice->addItem(TRANS("2 seconds"), 2);
    mCaptureBufferChoice->addItem(TRANS("5 seconds"), 5);
    mCaptureBufferChoice->addItem(TRANS("10 seconds"), 10);
    mCaptureBufferChoice->addItem(TRANS("30 seconds"), 30);
    mCaptureBufferChoice->addItem(TRANS("60 seconds"), 60);
    mCaptureBufferChoice->addItem(TRANS("120 seconds"), 120);


    mOptionsDumpPresetToClipboardButton = std::make_unique<TextButton>("dump");
    mOptionsDumpPresetToClipboardButton->setButtonText(TRANS("Dump Preset to clipboard"));
    mOptionsDumpPresetToClipboardButton->setLookAndFeel(&smallLNF);
    mOptionsDumpPresetToClipboardButton->addListener(this);

    mOptionsResetParamsButton = std::make_unique<TextButton>("reset");
    mOptionsResetParamsButton->setButtonText(TRANS("Reset Parameters"));
    mOptionsResetParamsButton->setLookAndFeel(&smallLNF);
    mOptionsResetParamsButton->onClick = [this] () {
        processor.resetParameters();
    };

    
    
    addAndMakeVisible(mSettingsTab.get());

    // same section headings as the Export panel
    for (auto [heading, text] : { std::pair<Label*, const char*>{ &mPlaybackHeading, "PLAYBACK" },
                                  std::pair<Label*, const char*>{ &mCaptureHeading, "CAPTURE" },
                                  std::pair<Label*, const char*>{ &mRecordingHeading, "RECORDING" },
                                  std::pair<Label*, const char*>{ &mInterfaceHeading, "INTERFACE" } })
    {
        heading->setText(TRANS(text), dontSendNotification);
        heading->setFont(Font(11.5f, Font::bold));
        heading->setColour(Label::textColourId, PaulXStretchColours::mutedText.withAlpha(0.75f));
        heading->setJustificationType(Justification::bottomLeft);
        mOptionsComponent->addAndMakeVisible(heading);
    }

    mOptionsComponent->addAndMakeVisible(mCaptureBufferChoice.get());
    mOptionsComponent->addAndMakeVisible(mOptionsCaptureBufferStaticLabel.get());
    mOptionsComponent->addAndMakeVisible(mOptionsLoadFileWithPluginButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsPlayWithTransportButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsCaptureWithTransportButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsRestorePlayStateButton.get());

    mOptionsComponent->addAndMakeVisible(mOptionsMutePassthroughWhenCaptureButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsMuteProcessedWhenCaptureButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsSaveCaptureToDiskButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsEndRecordingAfterMaxButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsSliderSnapToMouseButton.get());
#if JUCE_DEBUG
    mOptionsComponent->addAndMakeVisible(mOptionsDumpPresetToClipboardButton.get());
#endif
    mOptionsComponent->addAndMakeVisible(mOptionsShowTechnicalInfoButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsAllowTinyFFTButton.get());
    mOptionsComponent->addAndMakeVisible(mOptionsResetParamsButton.get());

    mOptionsComponent->addAndMakeVisible(mOptionsSliderSnapToMouseButton.get());

    mOptionsComponent->addAndMakeVisible(mRecFormatChoice.get());
    mOptionsComponent->addAndMakeVisible(mRecFormatChoice.get());
    mOptionsComponent->addAndMakeVisible(mRecBitsChoice.get());
    mOptionsComponent->addAndMakeVisible(mRecFormatStaticLabel.get());
    mOptionsComponent->addAndMakeVisible(mRecLocationButton.get());
    mOptionsComponent->addAndMakeVisible(mRecLocationStaticLabel.get());


    if (JUCEApplicationBase::isStandaloneApp() && getAudioDeviceManager && getAudioDeviceManager())
    {
        if (!mAudioDeviceSelector) {
            int minNumInputs  = std::numeric_limits<int>::max(), maxNumInputs  = 0,
            minNumOutputs = std::numeric_limits<int>::max(), maxNumOutputs = 0;

            auto updateMinAndMax = [] (int newValue, int& minValue, int& maxValue)
            {
                minValue = jmin (minValue, newValue);
                maxValue = jmax (maxValue, newValue);
            };

            /*
            if (channelConfiguration.size() > 0)
            {
                auto defaultConfig =  channelConfiguration.getReference (0);
                updateMinAndMax ((int) defaultConfig.numIns,  minNumInputs,  maxNumInputs);
                updateMinAndMax ((int) defaultConfig.numOuts, minNumOutputs, maxNumOutputs);
            }
             */

            if (auto* bus = processor.getBus (true, 0)) {
                auto maxsup = bus->getMaxSupportedChannels(128);
                updateMinAndMax (maxsup, minNumInputs, maxNumInputs);
                updateMinAndMax (bus->getDefaultLayout().size(), minNumInputs, maxNumInputs);
                if (bus->isNumberOfChannelsSupported(1)) {
                    updateMinAndMax (1, minNumInputs, maxNumInputs);
                }
                if (bus->isNumberOfChannelsSupported(0)) {
                    updateMinAndMax (0, minNumInputs, maxNumInputs);
                }
            }

            if (auto* bus = processor.getBus (false, 0)) {
                auto maxsup = bus->getMaxSupportedChannels(128);
                updateMinAndMax (maxsup, minNumOutputs, maxNumOutputs);
                updateMinAndMax (bus->getDefaultLayout().size(), minNumOutputs, maxNumOutputs);
                if (bus->isNumberOfChannelsSupported(1)) {
                    updateMinAndMax (1, minNumOutputs, maxNumOutputs);
                }
                if (bus->isNumberOfChannelsSupported(0)) {
                    updateMinAndMax (0, minNumOutputs, maxNumOutputs);
                }
            }


            minNumInputs  = jmin (minNumInputs,  maxNumInputs);
            minNumOutputs = jmin (minNumOutputs, maxNumOutputs);



            mAudioDeviceSelector = std::make_unique<AudioDeviceSelectorComponent>(*getAudioDeviceManager(),
                                                                                  minNumInputs, maxNumInputs,
                                                                                  minNumOutputs, maxNumOutputs,
                                                                                  false, // show MIDI input
                                                                                  false,
                                                                                  false, false);

#if JUCE_IOS || JUCE_ANDROID
            mAudioDeviceSelector->setItemHeight(44);
#endif

            // standalone: the processing channel counts follow the active device channels chosen in this tab,
            // so the separate In/Out controls are not shown
            mChannelsInAudioTab = true;
            mChannelsRow->setVisible(false);
            mWatchedDeviceManager = getAudioDeviceManager();
            mWatchedDeviceManager->addChangeListener(this);
            syncProcessingChannelsFromDevice();

            mAudioOptionsViewport = std::make_unique<Viewport>();
            mAudioOptionsViewport->setViewedComponent(mAudioDeviceSelector.get(), false);
            mAudioOptionsViewport->setScrollBarsShown(true, false); // the selector is wider than the view, see resized()
            mAudioDeviceSelector->setLookAndFeel(&audioFormLNF);
#if JUCE_WINDOWS
            mWindowsAudioPanel = std::make_unique<WindowsAudioPanel>(*mAudioOptionsViewport);
            auto& followOutput = mWindowsAudioPanel->followOutput;
            followOutput.setToggleState(processor.followsWindowsOutput(), dontSendNotification);
            followOutput.setTooltip("Use the Windows default output in shared Windows Audio modes.");
            followOutput.onClick = [this] {
                processor.setFollowWindowsOutput(mWindowsAudioPanel->followOutput.getToggleState());
                if (auto* manager = getAudioDeviceManager())
                    manager->sendChangeMessage();
            };
#endif
        }

        if (firsttime) {
            Component* audioPanel = mAudioOptionsViewport.get();
#if JUCE_WINDOWS
            audioPanel = mWindowsAudioPanel.get();
#endif
            mSettingsTab->addTab(TRANS("AUDIO"), PaulXStretchColours::panel, audioPanel, false);
        }

    }

    createAbout();

    mOtherOptionsViewport = std::make_unique<Viewport>();
    mOtherOptionsViewport->setViewedComponent(mOptionsComponent.get(), false);

    mSettingsTab->addTab(TRANS("OPTIONS"), PaulXStretchColours::panel, mOtherOptionsViewport.get(), false);
    mSettingsTab->addTab(TRANS("ABOUT"), PaulXStretchColours::panel, mAboutViewport.get(), false);

    setFocusContainerType(FocusContainerType::keyboardFocusContainer);

    mSettingsTab->setFocusContainerType(FocusContainerType::none);
    mSettingsTab->getTabbedButtonBar().setFocusContainerType(FocusContainerType::none);
    mSettingsTab->getTabbedButtonBar().setWantsKeyboardFocus(true);
    mSettingsTab->setWantsKeyboardFocus(true);
    for (int i=0; i < mSettingsTab->getTabbedButtonBar().getNumTabs(); ++i) {
        if (auto tabbut = mSettingsTab->getTabbedButtonBar().getTabButton(i)) {
            tabbut->setRadioGroupId(3);
            tabbut->setWantsKeyboardFocus(true);
        }
        if (auto tabcomp = mSettingsTab->getTabContentComponent(i)) {
            tabcomp->setFocusContainerType(FocusContainerType::focusContainer);
        }
    }

}

OptionsView::~OptionsView()
{
    if (mWatchedDeviceManager != nullptr)
        mWatchedDeviceManager->removeChangeListener(this);
}

void OptionsView::changeListenerCallback(ChangeBroadcaster*)
{
    syncProcessingChannelsFromDevice();
}

void OptionsView::syncProcessingChannelsFromDevice()
{
    if (mWatchedDeviceManager == nullptr)
        return;
    auto* device = mWatchedDeviceManager->getCurrentAudioDevice();
    if (device == nullptr)
        return;
    auto setCount = [] (AudioParameterInt* par, int count) {
        const int v = jlimit(par->getRange().getStart(), par->getRange().getEnd(), count);
        if (par->get() != v) {
            par->beginChangeGesture();
            par->setValueNotifyingHost(par->convertTo0to1((float)v));
            par->endChangeGesture();
        }
    };
    setCount(processor.getIntParameter(cpi_num_inchans), device->getActiveInputChannels().countNumberOfSetBits());
    setCount(processor.getIntParameter(cpi_num_outchans), device->getActiveOutputChannels().countNumberOfSetBits());
}

juce::Rectangle<int> OptionsView::getMinimumContentBounds() const {
    int defWidth = 200;
    int defHeight = 100;
    return Rectangle<int>(0,0,defWidth,defHeight);
}

juce::Rectangle<int> OptionsView::getPreferredContentBounds() const
{
    return Rectangle<int> (0, 0, 300, prefHeight);
}


void OptionsView::timerCallback(int timerid)
{

}

void OptionsView::grabInitialFocus()
{
    if (auto * butt = mSettingsTab->getTabbedButtonBar().getTabButton(mSettingsTab->getCurrentTabIndex())) {
        butt->setWantsKeyboardFocus(true);
        butt->grabKeyboardFocus();
    }
}


void OptionsView::configLabel(Label *label, bool val)
{
    if (val) {
        label->setFont(12);
        label->setColour(Label::textColourId, Colour(0x90eeeeee));
        label->setJustificationType(Justification::centred);
    }
    else {
        label->setFont(14);
        //label->setColour(Label::textColourId, Colour(0xaaeeeeee));
        label->setJustificationType(Justification::centredLeft);
    }
}

void OptionsView::configLevelSlider(Slider * slider)
{
    //slider->setVelocityBasedMode(true);
    //slider->setVelocityModeParameters(2.5, 1, 0.05);
    //slider->setTextBoxStyle(Slider::NoTextBox, true, 40, 18);
    slider->setSliderStyle(Slider::SliderStyle::LinearHorizontal);
    slider->setTextBoxStyle(Slider::TextBoxAbove, true, 50, 14);
    slider->setMouseDragSensitivity(128);
    slider->setScrollWheelEnabled(false);
    //slider->setPopupDisplayEnabled(true, false, this);
    slider->setColour(Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    slider->setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
    slider->setColour(Slider::textBoxTextColourId, Colour(0x90eeeeee));
    slider->setColour(TooltipWindow::textColourId, Colour(0xf0eeeeee));

    slider->setLookAndFeel(&sonoSliderLNF);
}

void OptionsView::configEditor(TextEditor *editor, bool passwd)
{
    editor->addListener(this);
    if (passwd)  {
        editor->setIndents(8, 6);
    } else {
        editor->setIndents(8, 8);
    }
}

void OptionsView::updateState(bool ignorecheck)
{
    mRecFormatChoice->setSelectedId((int)processor.getDefaultRecordingFormat(), dontSendNotification);
    mRecBitsChoice->setSelectedId((int)processor.getDefaultRecordingBitsPerSample(), dontSendNotification);

    File recdir = File(processor.getDefaultRecordingDirectory());
    String dispath = recdir.getRelativePathFrom(File::getSpecialLocation (File::userHomeDirectory));
    if (dispath.startsWith(".")) dispath = processor.getDefaultRecordingDirectory();
    mRecLocationButton->setButtonText(dispath);
    
    mOptionsLoadFileWithPluginButton->setToggleState(processor.m_load_file_with_state, dontSendNotification);
    mOptionsPlayWithTransportButton->setToggleState(processor.m_play_when_host_plays, dontSendNotification);
    mOptionsCaptureWithTransportButton->setToggleState(processor.m_capture_when_host_plays, dontSendNotification);
    mOptionsRestorePlayStateButton->setToggleState(processor.m_restore_playstate, dontSendNotification);
    mOptionsAllowTinyFFTButton->setToggleState(processor.m_allow_tiny_fft, dontSendNotification);
    mOptionsMutePassthroughWhenCaptureButton->setToggleState(processor.m_mute_while_capturing, dontSendNotification);
    mOptionsMuteProcessedWhenCaptureButton->setToggleState(processor.m_mute_processed_while_capturing, dontSendNotification);
    mOptionsSaveCaptureToDiskButton->setToggleState(processor.m_save_captured_audio, dontSendNotification);
    mOptionsEndRecordingAfterMaxButton->setToggleState(processor.m_auto_finish_record, dontSendNotification);
    mOptionsSliderSnapToMouseButton->setToggleState(processor.m_use_jumpsliders, dontSendNotification);
    mOptionsShowTechnicalInfoButton->setToggleState(processor.m_show_technical_info, dontSendNotification);

    auto caplen = processor.getFloatParameter(cpi_max_capture_len)->get();
    mCaptureBufferChoice->setSelectedId((int)caplen, dontSendNotification);
}

void OptionsView::createAbout()
{
    mAboutLabel = std::make_unique<Label>();
    
    String fftlib;
#if PS_USE_VDSP_FFT
    fftlib = "vDSP";
#elif PS_USE_PFFFT
    fftlib = "pffft";
#else
    fftlib = fftwf_version;
#endif
    String juceversiontxt = String("JUCE ") + String(JUCE_MAJOR_VERSION) + "." + String(JUCE_MINOR_VERSION);
    String title = String(JucePlugin_Name) + " " + String(JucePlugin_VersionString);
#ifdef JUCE_DEBUG
    title += " (DEBUG)";
#endif
    String vstInfo;
    if (processor.wrapperType == AudioProcessor::wrapperType_VST ||
        processor.wrapperType == AudioProcessor::wrapperType_VST3)
        vstInfo = "VST Plug-In Technology by Steinberg.\n\n";
    PluginHostType host;

    String text = title + "\n\n" +
    "Plugin/Application for extreme time stretching and other sound processing\nBuilt on " + String(__DATE__) + " " + String(__TIME__) + "\n"
    "Copyright (C) 2006-2011 Nasca Octavian Paul, Tg. Mures, Romania\n"
    "(C) 2017-2021 Xenakios\n"
    "(C) 2022 Jesse Chappell\n\n"
    +vstInfo;

    if (fftlib.isNotEmpty())
        text += String("Using ") + fftlib + String(" for FFT\n\n");


#if !JUCE_IOS
    if (PluginHostType::getPluginLoadedAs() == AudioProcessor::wrapperType_AAX) {
        text += juceversiontxt + String("\n\n");
    }
    else {
        text += juceversiontxt + String(" used under the GPL license.\n\n");
    }
#endif

    text += String("GPL licensed source code at : https://github.com/essej/paulxstretch\n");

    if (host.type != juce::PluginHostType::UnknownHost) {
        text += String("Running in : ") + host.getHostDescription()+ String("\n");
    }

    mAboutLabel->setJustificationType(Justification::centred);
    mAboutLabel->setText(text, dontSendNotification);

    mAboutViewport = std::make_unique<Viewport>();
    mAboutViewport->setViewedComponent(mAboutLabel.get(), false);

    //std::unique_ptr<SettingsComponent> contptr(content);
    int defWidth = 450;
    int defHeight = 350;
#if JUCE_IOS
    defWidth = 320;
    defHeight = 350;
#endif

    mAboutLabel->setSize (defWidth, defHeight);

}



void OptionsView::resized()
{
    int leftmargin = 10;
    int minw = 100;
    int minKnobWidth = 50;
    int minSliderWidth = 50;
    int minPannerWidth = 40;
    int maxPannerWidth = 100;
    int minitemheight = 28; // same as the Export panel
    int knobitemheight = 80;
    int minpassheight = 28;
    int setitemheight = 36;
    int minButtonWidth = 90;
    int sliderheight = 44;
    int inmeterwidth = 22 ;
    int outmeterwidth = 22 ;
    int servLabelWidth = 72;
    int iconheight = 24;
    int iconwidth = iconheight;
    int knoblabelheight = 18;
    int panbuttwidth = 26;

#if JUCE_IOS || JUCE_ANDROID
    // make the button heights a bit more for touchscreen purposes
    minitemheight = 44;
    knobitemheight = 90;
    minpassheight = 38;
    panbuttwidth = 32;
#endif

    FlexBox mainBox;
    mainBox.flexDirection = FlexBox::Direction::column;
    mainBox.items.add(FlexItem(100, minitemheight, *mSettingsTab).withMargin(0).withFlex(1));
    
    mainBox.performLayout(getLocalBounds().reduced(2, 2));

    auto innerbounds = mSettingsTab->getLocalBounds();

    if (mAudioDeviceSelector) {
        // JUCE ends the controls at 95% of the width: size it so they end formInset from the right edge
        const int formWidth = roundToInt((innerbounds.getWidth() - 2 * formInset) / 0.95f);
        mAudioDeviceSelector->setBounds(Rectangle<int>(0,0,formWidth,mAudioDeviceSelector->getHeight()));
    }
    mOptionsComponent->setBounds(Rectangle<int>(0,0,innerbounds.getWidth() - 10, minOptionsHeight));

    if (mAboutLabel) {
        mAboutLabel->setBounds(Rectangle<int>(0,0,innerbounds.getWidth() - 10, mAboutLabel->getHeight()));
    }

    
    FlexBox lfwpBox;
    lfwpBox.flexDirection = FlexBox::Direction::row;
    lfwpBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    lfwpBox.items.add(FlexItem(minw, minpassheight, *mOptionsLoadFileWithPluginButton).withMargin(0).withFlex(1));

    FlexBox pwtBox;
    pwtBox.flexDirection = FlexBox::Direction::row;
    pwtBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    pwtBox.items.add(FlexItem(minw, minpassheight, *mOptionsPlayWithTransportButton).withMargin(0).withFlex(1));

    FlexBox cwtBox;
    cwtBox.flexDirection = FlexBox::Direction::row;
    cwtBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    cwtBox.items.add(FlexItem(minw, minpassheight, *mOptionsCaptureWithTransportButton).withMargin(0).withFlex(1));

    FlexBox capbufBox;
    capbufBox.flexDirection = FlexBox::Direction::row;
    capbufBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    capbufBox.items.add(FlexItem(formLabelWidth, minitemheight, *mOptionsCaptureBufferStaticLabel).withMargin(0).withFlex(0));
    capbufBox.items.add(FlexItem(minw, minitemheight, *mCaptureBufferChoice).withMargin(0).withFlex(1));

    FlexBox rpsBox;
    rpsBox.flexDirection = FlexBox::Direction::row;
    rpsBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    rpsBox.items.add(FlexItem(minw, minpassheight, *mOptionsRestorePlayStateButton).withMargin(0).withFlex(1));

    
    FlexBox mpwcBox;
    mpwcBox.flexDirection = FlexBox::Direction::row;
    mpwcBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    mpwcBox.items.add(FlexItem(minw, minpassheight, *mOptionsMutePassthroughWhenCaptureButton).withMargin(0).withFlex(1));

    FlexBox mprwcBox;
    mprwcBox.flexDirection = FlexBox::Direction::row;
    mprwcBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    mprwcBox.items.add(FlexItem(minw, minpassheight, *mOptionsMuteProcessedWhenCaptureButton).withMargin(0).withFlex(1));

    FlexBox sctdBox;
    sctdBox.flexDirection = FlexBox::Direction::row;
    sctdBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    sctdBox.items.add(FlexItem(minw, minpassheight, *mOptionsSaveCaptureToDiskButton).withMargin(0).withFlex(1));

    FlexBox eramBox;
    eramBox.flexDirection = FlexBox::Direction::row;
    eramBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    eramBox.items.add(FlexItem(minw, minpassheight, *mOptionsEndRecordingAfterMaxButton).withMargin(0).withFlex(1));

    
    FlexBox ssnapBox;
    ssnapBox.flexDirection = FlexBox::Direction::row;
    ssnapBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    ssnapBox.items.add(FlexItem(minw, minpassheight, *mOptionsSliderSnapToMouseButton).withMargin(0).withFlex(1));

    FlexBox dumpBox;
    dumpBox.flexDirection = FlexBox::Direction::row;
    dumpBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    dumpBox.items.add(FlexItem(minw, minpassheight, *mOptionsDumpPresetToClipboardButton).withMargin(0).withFlex(1));

    FlexBox resetBox;
    resetBox.flexDirection = FlexBox::Direction::row;
    resetBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    resetBox.items.add(FlexItem(minw, minpassheight, *mOptionsResetParamsButton).withMargin(0).withFlex(1));

    FlexBox tinyfftBox;
    tinyfftBox.flexDirection = FlexBox::Direction::row;
    tinyfftBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    tinyfftBox.items.add(FlexItem(minw, minpassheight, *mOptionsAllowTinyFFTButton).withMargin(0).withFlex(1));

    FlexBox showtiBox;
    showtiBox.flexDirection = FlexBox::Direction::row;
    showtiBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    showtiBox.items.add(FlexItem(minw, minpassheight, *mOptionsShowTechnicalInfoButton).withMargin(0).withFlex(1));

    FlexBox optionsRecordDirBox;
    optionsRecordDirBox.flexDirection = FlexBox::Direction::row;
    optionsRecordDirBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    optionsRecordDirBox.items.add(FlexItem(formLabelWidth, minitemheight, *mRecLocationStaticLabel).withMargin(0).withFlex(0));
    optionsRecordDirBox.items.add(FlexItem(minButtonWidth, minitemheight, *mRecLocationButton).withMargin(0).withFlex(3));

    FlexBox optionsRecordFormatBox;
    optionsRecordFormatBox.flexDirection = FlexBox::Direction::row;
    optionsRecordFormatBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    optionsRecordFormatBox.items.add(FlexItem(formLabelWidth, minitemheight, *mRecFormatStaticLabel).withMargin(0).withFlex(0));
    optionsRecordFormatBox.items.add(FlexItem(minButtonWidth, minitemheight, *mRecFormatChoice).withMargin(0).withFlex(1));
    optionsRecordFormatBox.items.add(FlexItem(2, 4));
    optionsRecordFormatBox.items.add(FlexItem(80, minitemheight, *mRecBitsChoice).withMargin(0).withFlex(0.25));
    
    FlexBox channelsBox; // only used when there is no AUDIO tab (plugin): then the channels row lives here
    channelsBox.flexDirection = FlexBox::Direction::row;
    channelsBox.items.add(FlexItem(leftmargin, 12).withFlex(0));
    channelsBox.items.add(FlexItem(440, minitemheight, *mChannelsRow).withMargin(0).withFlex(0));

    int vgap = 0;

    FlexBox optionsBox;
    optionsBox.flexDirection = FlexBox::Direction::column;
    auto addHeading = [&] (Label& heading, bool first) {
        optionsBox.items.add(FlexItem(minw, 18, heading).withMargin({ first ? 8.0f : 12.0f, 0.0f, 4.0f, 11.0f }).withFlex(0));
    };
    auto addRow = [&] (FlexBox& row, int height) {
        optionsBox.items.add(FlexItem(minw, height, row).withMargin(2).withFlex(0));
        optionsBox.items.add(FlexItem(4, vgap));
    };

    addHeading(mPlaybackHeading, true);
    addRow(lfwpBox, minpassheight);
    addRow(rpsBox, minpassheight);
    addRow(pwtBox, minpassheight);
    addRow(tinyfftBox, minpassheight);
    if (!mChannelsInAudioTab)
        addRow(channelsBox, minitemheight);

    addHeading(mCaptureHeading, false);
    addRow(capbufBox, minitemheight);
    addRow(cwtBox, minpassheight);
    addRow(mpwcBox, minpassheight);
    addRow(mprwcBox, minpassheight);
    addRow(sctdBox, minpassheight);
    addRow(eramBox, minpassheight);

    addHeading(mRecordingHeading, false);
#if !(JUCE_IOS || JUCE_ANDROID)
    addRow(optionsRecordDirBox, minitemheight);
#endif
    addRow(optionsRecordFormatBox, minitemheight);

    addHeading(mInterfaceHeading, false);
    addRow(ssnapBox, minpassheight);
    addRow(showtiBox, minpassheight);

    optionsBox.items.add(FlexItem(4, 10));
    addRow(resetBox, minpassheight);
    optionsBox.items.add(FlexItem(4, 6));

#if JUCE_DEBUG
    optionsBox.items.add(FlexItem(4, vgap + 4));
    optionsBox.items.add(FlexItem(minw, minpassheight, dumpBox).withMargin(2).withFlex(0));
    optionsBox.items.add(FlexItem(4, vgap));
#endif

    minOptionsHeight = 0;
    for (auto & item : optionsBox.items) {
        minOptionsHeight += item.minHeight + item.margin.top + item.margin.bottom;
    }

    optionsBox.performLayout(mOptionsComponent->getLocalBounds());

    prefHeight = minOptionsHeight + mSettingsTab->getTabBarDepth() + 4; // + the 2px inset around the tabs
}

void OptionsView::showAudioTab()
{
    if (mSettingsTab->getNumTabs() == 3) {
        mSettingsTab->setCurrentTabIndex(0);
    }
}

void OptionsView::showOptionsTab()
{
    mSettingsTab->setCurrentTabIndex(mSettingsTab->getNumTabs() == 3 ? 1 : 0);
}

void OptionsView::showAboutTab()
{
    mSettingsTab->setCurrentTabIndex(mSettingsTab->getNumTabs() == 3 ? 2 : 1);
}


void OptionsView::optionsTabChanged (int newCurrentTabIndex)
{

}

void OptionsView::showWarnings()
{
}

void OptionsView::textEditorReturnKeyPressed (TextEditor& ed)
{
    DBG("Return pressed");
   // if (&ed == mOptionsUdpPortEditor.get()) {
   //     int port = mOptionsUdpPortEditor->getText().getIntValue();
   //     //changeUdpPort(port);
   // }
}

void OptionsView::textEditorEscapeKeyPressed (TextEditor& ed)
{
    DBG("escape pressed");
}

void OptionsView::textEditorTextChanged (TextEditor& ed)
{

}


void OptionsView::textEditorFocusLost (TextEditor& ed)
{
    // only one we care about live is udp port
    //if (&ed == mOptionsUdpPortEditor.get()) {
    //    int port = mOptionsUdpPortEditor->getText().getIntValue();
    //    //changeUdpPort(port);
    //}
}


void OptionsView::buttonClicked (Button* buttonThatWasClicked)
{
    if (buttonThatWasClicked == mRecLocationButton.get()) {
        // browse folder chooser
        SafePointer<OptionsView> safeThis (this);

        if (! RuntimePermissions::isGranted (RuntimePermissions::readExternalStorage))
        {
            RuntimePermissions::request (RuntimePermissions::readExternalStorage,
                                         [safeThis] (bool granted) mutable
                                         {
                if (granted)
                    safeThis->buttonClicked (safeThis->mRecLocationButton.get());
            });
            return;
        }

        chooseRecDirBrowser();
    }
    else if (buttonThatWasClicked == mOptionsDumpPresetToClipboardButton.get()) {
        ValueTree tree = processor.getStateTree(true, true);
        MemoryBlock destData;
        MemoryOutputStream stream(destData, true);
        tree.writeToStream(stream);
        String txt = Base64::toBase64(destData.getData(), destData.getSize());
        SystemClipboard::copyTextToClipboard(txt);
    }
}


void OptionsView::choiceButtonSelected(SonoChoiceButton *comp, int index, int ident)
{
    if (comp == mRecFormatChoice.get()) {
        processor.setDefaultRecordingFormat((PaulstretchpluginAudioProcessor::RecordFileFormat) ident);
    }
    else if (comp == mRecBitsChoice.get()) {
        processor.setDefaultRecordingBitsPerSample(ident);
    }
    else if (comp == mCaptureBufferChoice.get()) {
        *processor.getFloatParameter(cpi_max_capture_len) = (float) ident;
    }

}

void OptionsView::chooseRecDirBrowser()
{
    SafePointer<OptionsView> safeThis (this);

    if (FileChooser::isPlatformDialogAvailable())
    {
        File recdir = File(processor.getDefaultRecordingDirectory());

        mFileChooser.reset(new FileChooser(TRANS("Choose the folder for new recordings"),
                                           recdir,
                                           "",
                                           true, false, getTopLevelComponent()));



        mFileChooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
                                   [safeThis] (const FileChooser& chooser) mutable
                                   {
            auto results = chooser.getURLResults();
            if (safeThis != nullptr && results.size() > 0)
            {
                auto url = results.getReference (0);

                DBG("Chose directory: " <<  url.toString(false));

                if (url.isLocalFile()) {
                    File lfile = url.getLocalFile();
                    if (lfile.isDirectory()) {
                        safeThis->processor.setDefaultRecordingDirectory(lfile.getFullPathName());
                    } else {
                        safeThis->processor.setDefaultRecordingDirectory(lfile.getParentDirectory().getFullPathName());
                    }

                    safeThis->updateState();
                }
            }

            if (safeThis) {
                safeThis->mFileChooser.reset();
            }

        }, nullptr);

    }
    else {
        DBG("Need to enable code signing");
    }
}



void OptionsView::showPopTip(const String & message, int timeoutMs, Component * target, int maxwidth)
{
    popTip.reset(new BubbleMessageComponent());
    popTip->setAllowedPlacement(BubbleComponent::above);
    
    if (target) {
        if (auto * parent = target->findParentComponentOfClass<AudioProcessorEditor>()) {
            parent->addChildComponent (popTip.get());
        } else {
            addChildComponent(popTip.get());            
        }
    }
    else {
        addChildComponent(popTip.get());
    }
    
    AttributedString text(message);
    text.setJustification (Justification::centred);
    text.setColour (findColour (TextButton::textColourOffId));
    text.setFont(Font(12));
    if (target) {
        popTip->showAt(target, text, timeoutMs);
    }
    else {
        Rectangle<int> topbox(getWidth()/2 - maxwidth/2, 0, maxwidth, 2);
        popTip->showAt(topbox, text, timeoutMs);
    }
    popTip->toFront(false);
    //AccessibilityHandler::postAnnouncement(message, AccessibilityHandler::AnnouncementPriority::high);
}

void OptionsView::paint(Graphics & g)
{
    /*
    //g.fillAll (Colours::black);
    Rectangle<int> bounds = getLocalBounds();

    bounds.reduce(1, 1);
    bounds.removeFromLeft(3);
    
    g.setColour(bgColor);
    g.fillRoundedRectangle(bounds.toFloat(), 6.0f);
    g.setColour(outlineColor);
    g.drawRoundedRectangle(bounds.toFloat(), 6.0f, 0.5f);
*/
}

