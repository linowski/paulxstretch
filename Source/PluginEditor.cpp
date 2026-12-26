// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2017 Xenakios
// Copyright (C) 2020 Jesse Chappell

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <array>
#include "RenderSettingsComponent.h"

#include "CrossPlatformUtils.h"
#include "OptionsView.h"

namespace Theme = PaulXStretchColours;

// Transport icons drawn on a 24x24 grid so they share one visual style
enum class TransportIcon { SkipBack, Play, Pause, Loop, Freeze, Forward, Backward };

static std::unique_ptr<Drawable> makeTransportIcon(TransportIcon type, Colour colour)
{
    Path fillPath, strokePath;
    switch (type)
    {
        case TransportIcon::SkipBack:
            fillPath.addRoundedRectangle(5.0f, 6.0f, 2.5f, 12.0f, 1.0f);
            fillPath.addTriangle(19.0f, 6.0f, 19.0f, 18.0f, 9.5f, 12.0f);
            break;
        case TransportIcon::Play:
            fillPath.addTriangle(8.0f, 5.5f, 8.0f, 18.5f, 19.0f, 12.0f);
            fillPath = fillPath.createPathWithRoundedCorners(1.5f);
            break;
        case TransportIcon::Pause:
            fillPath.addRoundedRectangle(6.5f, 5.5f, 4.0f, 13.0f, 1.2f);
            fillPath.addRoundedRectangle(13.5f, 5.5f, 4.0f, 13.0f, 1.2f);
            break;
        case TransportIcon::Loop:
            strokePath.startNewSubPath(4.0f, 12.5f);
            strokePath.lineTo(4.0f, 10.5f);
            strokePath.quadraticTo(4.0f, 7.5f, 7.0f, 7.5f);
            strokePath.lineTo(18.5f, 7.5f);
            strokePath.startNewSubPath(15.5f, 4.5f);
            strokePath.lineTo(18.5f, 7.5f);
            strokePath.lineTo(15.5f, 10.5f);
            strokePath.startNewSubPath(20.0f, 11.5f);
            strokePath.lineTo(20.0f, 13.5f);
            strokePath.quadraticTo(20.0f, 16.5f, 17.0f, 16.5f);
            strokePath.lineTo(5.5f, 16.5f);
            strokePath.startNewSubPath(8.5f, 13.5f);
            strokePath.lineTo(5.5f, 16.5f);
            strokePath.lineTo(8.5f, 19.5f);
            break;
        case TransportIcon::Forward:
        case TransportIcon::Backward:
        {
            // direction arrow: a shaft with an open arrowhead
            const bool back = type == TransportIcon::Backward;
            const float tip = back ? 4.5f : 19.5f, tail = back ? 19.5f : 4.5f, head = back ? 10.5f : 13.5f;
            strokePath.startNewSubPath(tail, 12.0f);
            strokePath.lineTo(tip, 12.0f);
            strokePath.startNewSubPath(head, 6.0f);
            strokePath.lineTo(tip, 12.0f);
            strokePath.lineTo(head, 18.0f);
            break;
        }
        case TransportIcon::Freeze:
            for (int i = 0; i < 3; ++i) {
                const auto rot = AffineTransform::rotation(MathConstants<float>::pi / 3.0f * i, 12.0f, 12.0f);
                Path arm;
                arm.startNewSubPath(12.0f, 3.0f);
                arm.lineTo(12.0f, 21.0f);
                // small branches near both ends
                arm.startNewSubPath(9.5f, 4.5f);  arm.lineTo(12.0f, 7.0f);  arm.lineTo(14.5f, 4.5f);
                arm.startNewSubPath(9.5f, 19.5f); arm.lineTo(12.0f, 17.0f); arm.lineTo(14.5f, 19.5f);
                strokePath.addPath(arm, rot);
            }
            break;
    }

    if (!strokePath.isEmpty()) {
        PathStrokeType(1.9f, PathStrokeType::curved, PathStrokeType::rounded).createStrokedPath(fillPath, strokePath);
    }

    auto drawable = std::make_unique<DrawablePath>();
    // keep a fixed 24x24 frame so every icon gets the same scale and centring
    fillPath.addRectangle(0.0f, 0.0f, 0.001f, 0.001f);
    fillPath.addRectangle(23.999f, 23.999f, 0.001f, 0.001f);
    drawable->setPath(fillPath);
    drawable->setFill(colour);
    return drawable;
}

// waveform view background: the panel colour darkened toward the well (the selected range is drawn in
// the plain panel colour on top, so it stands out); the Waveform tab uses the same colour
static Colour waveformBackground() { return Theme::panel.interpolatedWith(Theme::well, 0.45f); }

static std::unique_ptr<Drawable> makePowerIcon(bool enabled)
{
    auto icon = std::unique_ptr<Drawable>(enabled
        ? Drawable::createFromImageData(BinaryData::power_sel_svg, BinaryData::power_sel_svgSize)
        : Drawable::createFromImageData(BinaryData::power_svg, BinaryData::power_svgSize));
    icon->replaceColour(enabled ? Colour(0xff7dc5f8) : Colour(0xffb2b2b2),
                        enabled ? Theme::accent : Theme::mutedText);
    return icon;
}

enum ParameterGroupIds
{
    HarmonicsGroup = 0,
    TonalNoiseGroup = 1,
    FrequencyShiftGroup = 2,
    PitchShiftGroup = 3,
    RatiosGroup = 4,
    FrequencySpreadGroup = 5,
    FilterGroup = 6,
    FreeFilterGroup = 7,
    CompressGroup = 8
};


//==============================================================================
PaulstretchpluginAudioProcessorEditor::PaulstretchpluginAudioProcessorEditor(PaulstretchpluginAudioProcessor& p)
	: AudioProcessorEditor(&p),
	m_wavecomponent(p.m_thumb.get(), p),
	processor(p), m_perfmeter(&p),
    m_free_filter_component(&p),
    m_wavefilter_tab(p.m_cur_tab_index),
	m_filefilter(p.m_afm->getWildcardForAllFormats(),String(),String())
{
    LookAndFeel::setDefaultLookAndFeel(&m_lookandfeel);
    setLookAndFeel(&m_lookandfeel);
	
	
	setWantsKeyboardFocus(true);
	m_wave_container = new Component;
    m_free_filter_component.getEnvelopeComponent()->set_envelope(processor.m_free_filter_envelope);
	m_free_filter_component.getEnvelopeComponent()->XFromNormalized = [this](double x) 
	{ 
		//return jmap<double>(pow(x, 3.0), 0.0, 1.0, 30.0, processor.getSampleRateChecked()/2.0);
		return 30.0*pow(1.05946309436, x*115.0);
	};
	m_free_filter_component.getEnvelopeComponent()->YFromNormalized = [this](double x)
	{
		return jmap<double>(x, 0.0, 1.0, -48.0, 12.0);
	};
    int tabdepth = 26;

#if JUCE_IOS
    tabdepth = 36;
#endif
    m_wavefilter_tab.setTabBarDepth(tabdepth);
    m_wavefilter_tab.getTabbedButtonBar().setMinimumTabScaleFactor(0.25f);

    addAndMakeVisible(&m_perfmeter);
	
	addAndMakeVisible(&m_import_button);
	m_import_button.setButtonText("Input file");
	m_import_button.setTooltip("Browse for an input audio file.");
	m_import_button.onClick = [this]()
	{ 
		toggleFileBrowser();
	};
	
	addAndMakeVisible(&m_settings_button);
	m_settings_button.setButtonText("Settings");
	m_settings_button.onClick = [this]() { showSettings(true); }; // toggles
	
    addAndMakeVisible(&m_render_button);
    m_render_button.setButtonText("Export");
    m_render_button.setTooltip("Export an audio file. Playback can stay paused.");
    m_render_button.onClick = [this]() { showRenderDialog(); };

    for (auto* caption : { &m_input_filename, &m_output_filename })
    {
        caption->setFont(12.0f);
        caption->setColour(Label::textColourId, Theme::mutedText);
        caption->setJustificationType(Justification::centredLeft);
        caption->setMinimumHorizontalScale(1.0f);
        addAndMakeVisible(caption);
    }
    updateFileNames();


    m_rewind_button = std::make_unique<DrawableButton>("rewind", DrawableButton::ButtonStyle::ImageFitted);
    auto rewimg = makeTransportIcon(TransportIcon::SkipBack, Theme::mutedText);
    auto rewoverimg = makeTransportIcon(TransportIcon::SkipBack, Theme::text);
    m_rewind_button->setImages(rewimg.get(), rewoverimg.get());
    m_rewind_button->setColour(TextButton::buttonColourId, Colours::transparentBlack);
    m_rewind_button->setColour(TextButton::buttonOnColourId, Colours::transparentBlack);
    m_rewind_button->setColour(DrawableButton::backgroundColourId, Theme::panel);
    m_rewind_button->setColour(DrawableButton::backgroundOnColourId, Colours::transparentBlack);

	addAndMakeVisible(m_rewind_button.get());
	m_rewind_button->setTitle("Return to start");
    m_rewind_button->setTooltip("Return to start");
	m_rewind_button->onClick = [this]()
	{
		processor.setParameter( cpi_rewind, 1.0f);
		//processor.getStretchSource()->seekPercent(processor.getStretchSource()->getPlayRange().getStart());
	};

	addAndMakeVisible(&m_info_label);
	m_info_label.setJustificationType(Justification::centred);
    m_info_label.setFont(14.0f);
    m_info_label.setColour(Label::textColourId, Theme::mutedText);


    m_recordingButton = std::make_unique<DrawableButton>("Record output", DrawableButton::ButtonStyle::ImageFitted);
    std::unique_ptr<Drawable> reconimg(Drawable::createFromImageData(BinaryData::record_output_active_svg, BinaryData::record_output_active_svgSize));
    std::unique_ptr<Drawable> recoffimg(Drawable::createFromImageData(BinaryData::record_output_svg, BinaryData::record_output_svgSize));
    reconimg->replaceColour(Colour(0xfff74848), Theme::recording);
    recoffimg->replaceColour(Colour(0xffcd2828), Theme::border);
    m_recordingButton->setImages(recoffimg.get(), nullptr, nullptr, nullptr, reconimg.get());
    m_recordingButton->setColour(DrawableButton::backgroundColourId, Theme::panel);
    m_recordingButton->setColour(DrawableButton::backgroundOnColourId, Theme::recordingPanel);
    addAndMakeVisible(m_recordingButton.get());
    //m_recordingButton->setColour(DrawableButton::backgroundOnColourId, Colours::transparentBlack);
    m_recordingButton->setTooltip(TRANS("Record the live output in real time. Click again to stop."));
    m_recordingButton->setTitle(TRANS("Record Output"));
    m_recordingButton->setClickingTogglesState(true);
    m_recordingButton->onClick = [this]() { toggleOutputRecording(); };

    m_fileRecordingLabel = std::make_unique<Label>("rectime", "");
    m_fileRecordingLabel->setJustificationType(Justification::centredLeft);
    m_fileRecordingLabel->setFont(12);
    m_fileRecordingLabel->setColour(Label::textColourId, Theme::recording);
    m_fileRecordingLabel->setAccessible(false);

    addAndMakeVisible(m_fileRecordingLabel.get());

    // shown in the elapsed-time spot after a recording finishes; opens the file in its default app
    m_openRecordingButton.setButtonText(TRANS("Open"));
    m_openRecordingButton.setMouseCursor(MouseCursor::PointingHandCursor);
    m_openRecordingButton.onClick = [this]() {
        if (m_lastRecordedFile.existsAsFile())
            m_lastRecordedFile.startAsProcess();
        else
            m_openRecordingButton.setVisible(false);
    };
    addChildComponent(m_openRecordingButton);

	m_wavecomponent.GetFileCallback = [this]() { return processor.getAudioFile(); };
	
    const auto& pars = processor.getParameters();
	for (int i=0;i<pars.size();++i)
	{
		AudioProcessorParameterWithID* parid = dynamic_cast<AudioProcessorParameterWithID*>(pars[i]);
		jassert(parid);
		bool notifyonlyonrelease = false;
		if (parid->paramID.startsWith("fftsize") || parid->paramID.startsWith("numoutchans") 
			|| parid->paramID.startsWith("numinchans"))
				notifyonlyonrelease = true;

        bool usedrawable = false;
        if (i == cpi_pause_enabled || i == cpi_looping_enabled || i == cpi_capture_trigger || i == cpi_freeze || i == cpi_reverse)
            usedrawable = true;


        int group_id = -1;
		if (i == cpi_harmonicsbw || i == cpi_harmonicsfreq || i == cpi_harmonicsgauss || i == cpi_numharmonics)
			group_id = HarmonicsGroup;
		if (i == cpi_octavesm2 || i == cpi_octavesm1 || i == cpi_octaves0 || i == cpi_octaves1 || i == cpi_octaves15 ||
			i == cpi_octaves2 || i==cpi_octaves_extra1 || i==cpi_octaves_extra2)
			group_id = -2; // -2 for not included in the main parameters page
		if (i >= cpi_octaves_ratio0 && i <= cpi_octaves_ratio7)
			group_id = -2;
		if ((i >= cpi_enable_spec_module0 && i <= cpi_enable_spec_module8))
			group_id = -2;
		if (i == cpi_tonalvsnoisebw || i == cpi_tonalvsnoisepreserve)
			group_id = TonalNoiseGroup;
		if (i == cpi_filter_low || i == cpi_filter_high || i == cpi_filter_tame)
			group_id = FilterGroup;
		if (i == cpi_compress)
			group_id = CompressGroup;
		if (i == cpi_spreadamount)
			group_id = FrequencySpreadGroup;
		if (i == cpi_frequencyshift)
			group_id = FrequencyShiftGroup;
		if (i == cpi_pitchshift)
			group_id = PitchShiftGroup;
		if (i == cpi_freefilter_scaley || i == cpi_freefilter_shiftx || i == cpi_freefilter_shifty ||
			i == cpi_freefilter_tilty || i == cpi_freefilter_randomy_amount || i == cpi_freefilter_randomy_numbands
			|| i == cpi_freefilter_randomy_rate)
			group_id = -2;
		if (group_id >= -1)
		{
			m_parcomps.emplace_back(std::make_unique<ParameterComponent>(pars[i], notifyonlyonrelease, usedrawable));
			m_parcomps.back()->m_group_id = group_id;

            if (group_id == -1) // only add ones that aren't in groups
                addAndMakeVisible(m_parcomps.back().get());
		}
		else
		{
			m_parcomps.push_back(nullptr);
		}
	}


    m_parcomps[cpi_peak_limiter]->getToggleButton()->setTooltip(
        "Reduce output peaks above -6 dBFS. Listening volume still depends on your device.");
    auto* mixSlider = m_parcomps[cpi_dry_wet]->getSlider();
    mixSlider->setTextValueSuffix("%");
    mixSlider->setTooltip("0% plays the original source. 100% plays the stretched source.");
    m_parcomps[cpi_dry_wet]->setEnabled(!processor.getBoolParameter(cpi_bypass_stretch)->get());
    m_parcomps[cpi_passthrough]->getToggleButton()->setTooltip("Play live audio input through the output.");
    m_parcomps[cpi_normalize_source]->getToggleButton()->setTooltip(
        "Measure the loaded audio's peak and add the gain that brings it to -2 dBFS, on top of Main volume. "
        "The stretched output can still end up a little louder or quieter than the source.");

    m_parcomps[cpi_num_inchans]->getSlider()->setSliderStyle(Slider::SliderStyle::IncDecButtons);
    m_parcomps[cpi_num_inchans]->getSlider()->setTextBoxStyle(Slider::TextEntryBoxPosition::TextBoxLeft, false, 30, 34);
    m_parcomps[cpi_num_outchans]->getSlider()->setSliderStyle(Slider::SliderStyle::IncDecButtons);
    m_parcomps[cpi_num_outchans]->getSlider()->setTextBoxStyle(Slider::TextEntryBoxPosition::TextBoxLeft, false, 30, 34);

    removeChildComponent(m_parcomps[cpi_bypass_stretch].get());


    // the transport buttons are tall now; inner padding keeps their icons a comfortable size
    m_rewind_button->setEdgeIndent(11);
    for (int pid : { cpi_pause_enabled, cpi_looping_enabled, cpi_reverse, cpi_freeze })
        if (auto* but = m_parcomps[pid]->getDrawableButton())
            but->setEdgeIndent(11);

    if (auto * pausebut = m_parcomps[cpi_pause_enabled]->getDrawableButton()) {
        // toggle state == paused. Playing: highlighted with a pause icon. Paused: plain with a play icon.
        // active states use inverted contrast: solid colour fill, dark icon
        auto pauseimg = makeTransportIcon(TransportIcon::Pause, Theme::canvas);
        auto playimg = makeTransportIcon(TransportIcon::Play, Theme::mutedText);
        auto playoverimg = makeTransportIcon(TransportIcon::Play, Theme::text);
        pausebut->setImages(pauseimg.get(), nullptr, nullptr, nullptr, playimg.get(), playoverimg.get());
        pausebut->setColour(DrawableButton::backgroundColourId, Theme::accent);   // playing
        pausebut->setColour(DrawableButton::backgroundOnColourId, Theme::panel);  // paused
        pausebut->setTooltip("Play / Pause");
    }

    if (auto * loopbut = m_parcomps[cpi_looping_enabled]->getDrawableButton()) {
        auto loopoff = makeTransportIcon(TransportIcon::Loop, Theme::mutedText);
        auto loopover = makeTransportIcon(TransportIcon::Loop, Theme::text);
        auto loopon = makeTransportIcon(TransportIcon::Loop, Theme::canvas);
        loopbut->setImages(loopoff.get(), loopover.get(), nullptr, nullptr, loopon.get());
        loopbut->setTooltip("Loop");
        loopbut->setColour(DrawableButton::backgroundColourId, Theme::panel);
        loopbut->setColour(DrawableButton::backgroundOnColourId, Theme::accent);
    }

    if (auto * recbut = m_parcomps[cpi_capture_trigger]->getDrawableButton()) {
        std::unique_ptr<Drawable> ireconimg(Drawable::createFromImageData(BinaryData::record_input_active_svg, BinaryData::record_input_active_svgSize));
        std::unique_ptr<Drawable> irecoffimg(Drawable::createFromImageData(BinaryData::record_input_svg, BinaryData::record_input_svgSize));
        ireconimg->replaceColour(Colour(0xfff74848), Theme::recording);
        irecoffimg->replaceColour(Colour(0xffcd2828), Theme::border);
        recbut->setImages(irecoffimg.get(), nullptr, nullptr, nullptr, ireconimg.get());
        recbut->setColour(DrawableButton::backgroundColourId, Theme::panel);
        recbut->setColour(DrawableButton::backgroundOnColourId, Theme::recordingPanel);
        recbut->setTooltip("Capture live audio input. Click again to finish.");
    }

    if (auto * revbut = m_parcomps[cpi_reverse]->getDrawableButton()) {
        // direction: forward arrow (muted) normally, backward arrow (teal) when reversed
        // there is always a direction, so the button always looks active: solid teal, dark arrow (-> or <-)
        auto fwd = makeTransportIcon(TransportIcon::Forward, Theme::canvas);
        auto back = makeTransportIcon(TransportIcon::Backward, Theme::canvas);
        revbut->setImages(fwd.get(), nullptr, nullptr, nullptr, back.get());
        revbut->setColour(DrawableButton::backgroundColourId, Theme::accent);
        revbut->setColour(DrawableButton::backgroundOnColourId, Theme::accent);
        revbut->setTooltip("Direction: play the source forwards or in reverse");
    }

    if (auto * freezebut = m_parcomps[cpi_freeze]->getDrawableButton()) {
        auto freezeoff = makeTransportIcon(TransportIcon::Freeze, Theme::mutedText);
        auto freezeover = makeTransportIcon(TransportIcon::Freeze, Theme::text);
        auto freezeon = makeTransportIcon(TransportIcon::Freeze, Theme::canvas); // dark snowflake on ice blue (the waveform's freeze colour)
        freezebut->setImages(freezeoff.get(), freezeover.get(), nullptr, nullptr, freezeon.get());
        freezebut->setTooltip("Freeze");
        // flush the prebuffer on the click itself so freezing/unfreezing is heard immediately
        // (the button's listener has already set the parameter when onClick runs)
        freezebut->onClick = [this]() {
            if (const auto pos = processor.tryGetPlaybackPosition(Time::getMillisecondCounterHiRes()))
                processor.seekPlayback(*pos);
            flushPrebufferOnSettingChanges(true); // take the new state as the baseline: no second flush
        };
        freezebut->setColour(DrawableButton::backgroundColourId, Theme::panel);
        freezebut->setColour(DrawableButton::backgroundOnColourId, Theme::freeze);
    }


#if JUCE_IOS
    // just don't include chan counts on ios for now
    removeChildComponent(m_parcomps[cpi_num_inchans].get());
    removeChildComponent(m_parcomps[cpi_num_outchans].get());
#endif


    m_groupviewport = std::make_unique<Viewport>();
    m_groupcontainer = std::make_unique<Component>();
    m_groupviewport->setViewedComponent(m_groupcontainer.get(), false);
    // no visible scrollbars: the rows always use the full width (so they line up with the top bar, Stretch row
    // and waveform); when the window is too short they still scroll with the mouse wheel
    m_groupviewport->setScrollBarsShown(false, false, true, false);

    addAndMakeVisible(m_groupviewport.get());

    m_stretchgroup = std::make_unique<ParameterGroupComponent>("", -1, &processor, true);
    m_stretchgroup->allowDisableFade = false;
    m_stretchgroup->setToggleEnabled( ! *processor.getBoolParameter(cpi_bypass_stretch));
    if (*processor.getBoolParameter(cpi_bypass_stretch)) {
        m_stretchgroup->addParameterComponent(m_parcomps[cpi_dryplayrate].get());
        removeChildComponent(m_parcomps[cpi_stretchamount].get());
    } else {
        m_stretchgroup->addParameterComponent(m_parcomps[cpi_stretchamount].get());
        removeChildComponent(m_parcomps[cpi_dryplayrate].get());
    }
    m_stretchgroup->addParameterComponent(m_parcomps[cpi_fftsize].get());
    m_parcomps[cpi_fftsize]->setAccentColour(Theme::fftWindow); // matches the FFT window overlay on the waveform
    // FFT size only reaches the engine on release, but the waveform's FFT band follows the slider while dragging
    m_parcomps[cpi_fftsize]->getSlider()->onValueChange = [this]() { updateWaveformAudioInfo(); };
    m_stretchgroup->addParameterComponent(m_parcomps[cpi_smear].get());
    m_parcomps[cpi_smear]->setAccentColour(Theme::smear); // matches the smear shading on the waveform
    m_parcomps[cpi_smear]->getSlider()->setTooltip("Phase randomness. 100% = classic PaulStretch wash, 0% = phase-coherent (closest to the source; at 1.0x almost the original).");
    // stretch amount: snap to 1x and doublings, and give it more room than FFT size / Smear
    m_parcomps[cpi_stretchamount]->getMySlider()->setSnapPoints({ 1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0, 128.0, 256.0, 512.0 });
    m_parcomps[cpi_stretchamount]->getSlider()->setTooltip("Stretch factor. Snaps to 1x, 2x, 4x, 8x ... while dragging; hold Shift for in-between values.");
    m_parcomps[cpi_stretchamount]->setLayoutFlex(1.8f);
    m_parcomps[cpi_dryplayrate]->setLayoutFlex(1.8f);
    // playback rate (shown when Stretch is off): 2 decimals, and snaps to normal speed and simple ratios;
    // double-click (slider or label) resets to 1.0 = normal speed
    m_parcomps[cpi_dryplayrate]->getSlider()->setNumDecimalPlacesToDisplay(2);
    m_parcomps[cpi_dryplayrate]->getMySlider()->setSnapPoints({ 0.25, 0.5, 1.0, 2.0, 4.0 });
    // FFT size: each 0.1 step doubles the window (with normal prebuffering), so snap there
    m_parcomps[cpi_fftsize]->getSlider()->setNumDecimalPlacesToDisplay(2);
    m_parcomps[cpi_fftsize]->getMySlider()->setSnapPoints({ 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9 });
    m_parcomps[cpi_fftsize]->getSlider()->setTooltip("FFT window size: larger = smoother, smaller = more detailed/grainy. Each 0.1 step doubles the window; snaps there (hold Shift for in-between). Double-click to reset.");
    // Smear: whole percent, snaps at quarters
    m_parcomps[cpi_smear]->getSlider()->setNumDecimalPlacesToDisplay(0);
    m_parcomps[cpi_smear]->getMySlider()->setSnapPoints({ 0.0, 25.0, 50.0, 75.0, 100.0 });
    m_parcomps[cpi_dryplayrate]->getSlider()->setTooltip("Playback rate (1.0 = normal speed). Snaps to 0.25x, 0.5x, 1x, 2x, 4x; hold Shift for in-between values. Double-click to reset.");
    // the primary stretch controls get bold labels
    m_parcomps[cpi_stretchamount]->setLabelBold(true);
    m_parcomps[cpi_dryplayrate]->setLabelBold(true);
    m_parcomps[cpi_fftsize]->setLabelBold(true);
    m_parcomps[cpi_smear]->setLabelBold(true);
    m_stretchgroup->EnabledChangedCallback = [this]() {
        toggleBool(processor.getBoolParameter(cpi_bypass_stretch));
        m_stretchgroup->setToggleEnabled( ! *processor.getBoolParameter(cpi_bypass_stretch));
        m_stretchgroup->updateParameterComponents();
    };

    addAndMakeVisible(m_stretchgroup.get());


    m_binauralgroup = std::make_unique<ParameterGroupComponent>("", -1, &processor, true);
    //m_binauralgroup->setBackgroundColor(Colour(0xff332244));
    m_binauralgroup->setToggleEnabled( *processor.getBoolParameter(cpi_binauralbeats));
    m_binauralgroup->addParameterComponent(m_parcomps[cpi_binauralbeats_mono].get());
    m_binauralgroup->addParameterComponent(m_parcomps[cpi_binauralbeats_mode].get());
    m_binauralgroup->addParameterComponent(m_parcomps[cpi_binauralbeats_freq].get());
    m_parcomps[cpi_binauralbeats_freq]->getSlider()->setNumDecimalPlacesToDisplay(2);
    m_binauralgroup->EnabledChangedCallback = [this]() {
        toggleBool(processor.getBoolParameter(cpi_binauralbeats));
        m_binauralgroup->setToggleEnabled( *processor.getBoolParameter(cpi_binauralbeats));
        m_binauralgroup->updateParameterComponents();
    };

    m_groupcontainer->addAndMakeVisible(m_binauralgroup.get());
    removeChildComponent(m_parcomps[cpi_binauralbeats].get());



    m_posgroup = std::make_unique<ParameterGroupComponent>("", -1, &processor, false);
    m_posgroup->addParameterComponent(m_parcomps[cpi_loopxfadelen].get());
    m_posgroup->addParameterComponent(m_parcomps[cpi_onsetdetection].get());
    m_posgroup->addParameterComponent(m_parcomps[cpi_soundstart].get());
    m_posgroup->addParameterComponent(m_parcomps[cpi_soundend].get());

    m_groupcontainer->addAndMakeVisible(m_posgroup.get());


    auto harmgroup = std::make_unique<ParameterGroupComponent>("", HarmonicsGroup, &processor);
    harmgroup->addParameterComponent(m_parcomps[cpi_numharmonics].get());
    harmgroup->addParameterComponent(m_parcomps[cpi_harmonicsfreq].get());
    harmgroup->addParameterComponent(m_parcomps[cpi_harmonicsbw].get());
    harmgroup->addParameterComponent(m_parcomps[cpi_harmonicsgauss].get());
    harmgroup->EnabledChangedCallback = [this]() {
        processor.setDirty();
    };

    m_groupcontainer->addAndMakeVisible(harmgroup.get());
    m_pargroups.insert( {HarmonicsGroup, std::move(harmgroup) });

    auto tonegroup = std::make_unique<ParameterGroupComponent>("", TonalNoiseGroup, &processor);
    tonegroup->addParameterComponent(m_parcomps[cpi_tonalvsnoisebw].get());
    tonegroup->addParameterComponent(m_parcomps[cpi_tonalvsnoisepreserve].get());
    tonegroup->EnabledChangedCallback = [this]() {
        processor.setDirty();
    };
    m_groupcontainer->addAndMakeVisible(tonegroup.get());
    m_pargroups.insert( {TonalNoiseGroup, std::move(tonegroup) });

    auto fsgroup = std::make_unique<ParameterGroupComponent>("", FrequencyShiftGroup, &processor);
    fsgroup->addParameterComponent(m_parcomps[cpi_frequencyshift].get());
    fsgroup->EnabledChangedCallback = [this]() {
        processor.setDirty();
    };
    m_groupcontainer->addAndMakeVisible(fsgroup.get());
    m_pargroups.insert( {FrequencyShiftGroup, std::move(fsgroup) });

    auto psgroup = std::make_unique<ParameterGroupComponent>("", PitchShiftGroup, &processor);
    psgroup->addParameterComponent(m_parcomps[cpi_pitchshift].get());
    // semitones: snap to octaves (and unison) while dragging; Shift bypasses the snapping
    m_parcomps[cpi_pitchshift]->getMySlider()->setSnapPoints({ -36.0, -24.0, -12.0, 0.0, 12.0, 24.0, 36.0 });
    m_parcomps[cpi_pitchshift]->getSlider()->setTooltip("Pitch shift in semitones (12 = one octave). Snaps to octaves while dragging; hold Shift for fine values.");    psgroup->EnabledChangedCallback = [this]() {
        processor.setDirty();
    };
    m_groupcontainer->addAndMakeVisible(psgroup.get());
    m_pargroups.insert( {PitchShiftGroup, std::move(psgroup) });

    auto spreadgroup = std::make_unique<ParameterGroupComponent>("", FrequencySpreadGroup, &processor);
    spreadgroup->addParameterComponent(m_parcomps[cpi_spreadamount].get());
    spreadgroup->EnabledChangedCallback = [this]() {
        processor.setDirty();
    };
    m_groupcontainer->addAndMakeVisible(spreadgroup.get());
    m_pargroups.insert( {FrequencySpreadGroup, std::move(spreadgroup) });

    auto filtgroup = std::make_unique<ParameterGroupComponent>("", FilterGroup, &processor);
    filtgroup->addParameterComponent(m_parcomps[cpi_filter_low].get());
    filtgroup->addParameterComponent(m_parcomps[cpi_filter_high].get());
    filtgroup->addParameterComponent(m_parcomps[cpi_filter_tame].get());
    m_parcomps[cpi_filter_tame]->getSlider()->setTooltip(
        "Softly pulls down narrow peaks that stick out above their surroundings (whistles, ringing, thin harmonics). "
        "Higher values catch smaller peaks and reduce them more. Broad tone colour is kept. 0 = off.");
    m_parcomps[cpi_filter_tame]->getSlider()->setNumDecimalPlacesToDisplay(0);
    if (auto * slid = m_parcomps[cpi_filter_low]->getSlider()) {
        slid->setNumDecimalPlacesToDisplay(0);
    }
    if (auto * slid = m_parcomps[cpi_filter_high]->getSlider()) {
        slid->setNumDecimalPlacesToDisplay(0);
    }
    filtgroup->EnabledChangedCallback = [this]() {
        processor.setDirty();
    };
    m_groupcontainer->addAndMakeVisible(filtgroup.get());
    m_pargroups.insert( {FilterGroup, std::move(filtgroup) });

    auto compgroup = std::make_unique<ParameterGroupComponent>("", CompressGroup, &processor);
    compgroup->addParameterComponent(m_parcomps[cpi_compress].get());
    compgroup->EnabledChangedCallback = [this]() {
        processor.setDirty();
    };
    m_groupcontainer->addAndMakeVisible(compgroup.get());
    m_pargroups.insert( {CompressGroup, std::move(compgroup) });

    // Ratios and Free filter are edited in their own tabs, but get a row here so they
    // take part in the processing order like every other module.
    for (auto [gid, title] : { std::pair<int, const char*>{ RatiosGroup, "Ratio mixer" },
                               std::pair<int, const char*>{ FreeFilterGroup, "Free filter" } }) {
        auto tabgroup = std::make_unique<ParameterGroupComponent>(title, gid, &processor);
        tabgroup->EnabledChangedCallback = [this]() {
            processor.setDirty();
        };
        tabgroup->Clicked = [this, gid = gid]() { showSpectralGroupTab(gid); };
        tabgroup->setTooltip(String("Click to show or hide the ") + title + " editor, drag to change the processing order.");
        tabgroup->setExpandableContent(gid == RatiosGroup ? (Component*)&m_ratiomixeditor : (Component*)&m_free_filter_component,
                                       gid == RatiosGroup ? 240 : 260);
        tabgroup->ExpandedChanged = [this]() { resized(); };
        tabgroup->setResetAction([this, gid = gid]() { resetSpectralModule(gid); });
        m_groupcontainer->addAndMakeVisible(tabgroup.get());
        m_pargroups.insert({ gid, std::move(tabgroup) });
    }

    for (auto& group : m_pargroups) {
        setupSpectralGroupReordering(group.second.get());
    }


	//m_parcomps[cpi_dryplayrate]->getSlider()->setSkewFactorFromMidPoint(1.0);
	//addAndMakeVisible(&m_specvis);
	m_wave_container->addAndMakeVisible(&m_zs);
	m_zs.RangeChanged = [this](Range<double> r)
	{
		m_wavecomponent.setViewRange(r);
		processor.m_wave_view_range = r;
	};
	m_zs.setRange(processor.m_wave_view_range, true);
	
	m_wavecomponent.ViewRangeChangedCallback = [this](Range<double> rng)
	{
		m_zs.setRange(rng, false);
		processor.m_wave_view_range = rng;
	};
	m_wavecomponent.TimeSelectionChangedCallback = [this](Range<double> range, int which)
	{
		*processor.getFloatParameter(cpi_soundstart) = range.getStart();
		*processor.getFloatParameter(cpi_soundend) = range.getEnd();
		if (which == 2)
			return; // another region became active: the click or drag that caused it decides where to play
		// when a selection change is finished (mouse released), flush the prebuffer by seeking: otherwise
		// audio already rendered from the old range keeps playing for a while. Stay at the current position
		// if it's inside the new selection, else start at its beginning.
		const double now = Time::getMillisecondCounterHiRes();
		const auto pos = processor.tryGetPlaybackPosition(now);
		if (which == 1)
		{
			processor.setPlayRangeAndSeek(range, pos && range.contains(*pos) ? *pos : playStartFor(range));
			m_lastSelectionFlush = now;
		}
		else if (pos && !range.contains(*pos) && now - m_lastSelectionFlush > 150.0)
		{
			// while dragging/redrawing: once playback falls outside the selection, jump to its start
			// (throttled, so moving the selection auditions it without stuttering)
			processor.setPlayRangeAndSeek(range, playStartFor(range));
			m_lastSelectionFlush = now;
		}
	};
	m_wavecomponent.SeekCallback = [this](double pos)
	{
		// inside the selection: play it from there. Outside it: play the file from there and keep the selection
		const auto selection = processor.getTimeSelection();
		if (pos >= selection.getStart() - 1.0e-4 && pos <= selection.getEnd() + 1.0e-4) // the parameters are rounded to 0.0001
			processor.setPlayRangeAndSeek(selection, pos);
		else if (pos >= 0.0 && pos <= 1.0)
			processor.playOutsideSelection(pos);
	};
	
	m_ratiomixeditor.GetParameterValue = [this](int which, int index)
	{
		if (which == 0)
			return (double)*processor.getFloatParameter((int)cpi_octaves_ratio0 + index);
		if (which == 1)
		{
			if (index == 0)
				return (double)*processor.getFloatParameter(cpi_octavesm2);
			if (index == 1)
				return (double)*processor.getFloatParameter(cpi_octavesm1);
			if (index == 2)
				return (double)*processor.getFloatParameter(cpi_octaves0);
			if (index == 3)
				return (double)*processor.getFloatParameter(cpi_octaves1);
			if (index == 4)
				return (double)*processor.getFloatParameter(cpi_octaves15);
			if (index == 5)
				return (double)*processor.getFloatParameter(cpi_octaves2);
			if (index == 6)
				return (double)*processor.getFloatParameter(cpi_octaves_extra1);
			if (index == 7)
				return (double)*processor.getFloatParameter(cpi_octaves_extra2);
		}
			
		return 0.0;
	};
	m_ratiomixeditor.OnRatioLevelChanged = [this](int index, double val)
	{
		if (index == 0)
			*processor.getFloatParameter(cpi_octavesm2) = val;
		if (index == 1)
			*processor.getFloatParameter(cpi_octavesm1) = val;
		if (index == 2)
			*processor.getFloatParameter(cpi_octaves0) = val;
		if (index == 3)
			*processor.getFloatParameter(cpi_octaves1) = val;
		if (index == 4)
			*processor.getFloatParameter(cpi_octaves15) = val;
		if (index == 5)
			*processor.getFloatParameter(cpi_octaves2) = val;
		if (index == 6)
			*processor.getFloatParameter(cpi_octaves_extra1) = val;
		if (index == 7)
			*processor.getFloatParameter(cpi_octaves_extra2) = val;
	};
	m_ratiomixeditor.OnRatioChanged = [this](int index, double val)
	{
		*processor.getFloatParameter((int)cpi_octaves_ratio0 + index) = val;
	};
	m_wave_container->addAndMakeVisible(&m_wavecomponent);

	// transparent page: the waveform draws its own rounded card, and the editor background shows around it
	m_wavefilter_tab.addTab("Waveform", Colours::transparentBlack, m_wave_container, true);
	// Ratio mixer and Free filter are edited in their (expandable) rows now; the bottom shows only the waveform
	//m_wavefilter_tab.addTab("Spectrum", Colours::white, &m_sonogram, false);


	m_wavefilter_tab.setTabBarDepth(0); // no tab bar unless the controls get their own tab (very short windows)

	addAndMakeVisible(&m_wavefilter_tab);

    // clicking these must not take keyboard focus: Space should always reach the editor (play/pause)
    for (Component* c : std::initializer_list<Component*>{ &m_import_button, &m_render_button, &m_settings_button,
                                                           m_rewind_button.get(), m_recordingButton.get(), &m_perfmeter })
        if (c != nullptr) {
            c->setWantsKeyboardFocus(false);
            c->setMouseClickGrabsKeyboardFocus(false);
        }

    auto defbounds = processor.getLastPluginBounds();

    setSize (defbounds.getWidth(), defbounds.getHeight());

    // grow the window on load so all controls fit (resized() above computed m_fitHeight), capped to the screen
    if (m_fitHeight > getHeight()) {
        int maxh = 4000;
        if (auto* display = Desktop::getInstance().getDisplays().getPrimaryDisplay())
            maxh = display->userArea.getHeight() - 60;
        const int newh = jmin(m_fitHeight, maxh);
        if (newh > getHeight())
            setSize(getWidth(), newh);
    }

    startTimer(1, 100);
	startTimer(2, 1000);
	startTimer(3, 200);
	startTimer(5, 30); // watches for setting changes to flush the prebuffer
	m_wavecomponent.setTimerEnabled(true);


    setResizeLimits(320, 430, 40000, 4000);

    setResizable(true, !JUCEApplicationBase::isStandaloneApp());

#if JUCE_MAC
    disableAppNap();
#endif
}

PaulstretchpluginAudioProcessorEditor::~PaulstretchpluginAudioProcessorEditor()
{
    LookAndFeel::setDefaultLookAndFeel(nullptr);
    setLookAndFeel(nullptr);
	//Logger::writeToLog("PaulX Editor destroyed");
}

// Spectral settings, module power and order are applied while audio is rendered ahead into the prebuffer,
// so after a change the queued (old) audio would keep playing for a while. When the user changes something,
// flush the queue by seeking to the current position, so the change is heard right away.
void PaulstretchpluginAudioProcessorEditor::flushPrebufferOnSettingChanges(bool snapshotOnly)
{
    const double now = Time::getMillisecondCounterHiRes();
    // user activity: a button held now (dragging), or a click in the last moment (quick clicks between timer ticks)
    const auto sinceLastMouseDownMs = (Time::getCurrentTime() - Desktop::getInstance().getMainMouseSource().getLastMouseDownTime()).inMilliseconds();
    if (ModifierKeys::currentModifiers.isAnyMouseButtonDown() || sinceLastMouseDownMs < 500)
        m_lastUserMouseActivity = now;

    // snapshot of everything that shapes the processed sound (transport and selection excluded:
    // the selection already flushes on its own)
    // which module a parameter belongs to (-1 = not a switchable spectral module)
    auto moduleOf = [] (int i) -> int {
        switch (i)
        {
            case cpi_numharmonics: case cpi_harmonicsfreq: case cpi_harmonicsbw: case cpi_harmonicsgauss: return HarmonicsGroup;
            case cpi_tonalvsnoisebw: case cpi_tonalvsnoisepreserve: return TonalNoiseGroup;
            case cpi_frequencyshift: return FrequencyShiftGroup;
            case cpi_pitchshift: return PitchShiftGroup;
            case cpi_spreadamount: return FrequencySpreadGroup;
            case cpi_filter_low: case cpi_filter_high: case cpi_filter_tame: return FilterGroup;
            case cpi_compress: return CompressGroup;
            default: break;
        }
        if ((i >= cpi_octavesm2 && i <= cpi_octaves2) || (i >= cpi_octaves_extra1 && i <= cpi_octaves_ratio7))
            return RatiosGroup;
        if (i >= cpi_freefilter_shiftx && i <= cpi_freefilter_randomy_amount)
            return FreeFilterGroup;
        return -1;
    };
    const bool binauralOn = processor.getBoolParameter(cpi_binauralbeats)->get();

    std::vector<float> snapshot;
    const auto& pars = processor.getParameters();
    snapshot.reserve((size_t)pars.size() + 16);
    for (int i = 0; i < pars.size(); ++i)
    {
        if (i == cpi_pause_enabled || i == cpi_capture_trigger || i == cpi_rewind || i == cpi_soundstart
            || i == cpi_soundend || i == cpi_passthrough || i == cpi_looping_enabled)
            continue;
        // settings of a switched-off module don't change the sound: ignore them (switching the module on/off
        // itself still counts, through its enable parameter)
        if (const int module = moduleOf(i); module >= 0 && !isSpectrumProcGroupEnabled(module))
            continue;
        if (!binauralOn && (i == cpi_binauralbeats_mono || i == cpi_binauralbeats_freq || i == cpi_binauralbeats_mode))
            continue;
        snapshot.push_back(pars[i]->getValue());
    }
    for (auto& sp : processor.getStretchSource()->getSpectrumProcessOrder())
        snapshot.push_back((float)sp.m_index);

    if (snapshotOnly)
    {
        // caller already flushed: just record the current state
        m_lastSettingsSnapshot = std::move(snapshot);
        m_settingsFlushPending = false;
        m_lastSettingsFlush = now;
        return;
    }

    if (!m_lastSettingsSnapshot.empty() && snapshot != m_lastSettingsSnapshot
        && now - m_lastUserMouseActivity < 1000.0) // only for the user's own edits, not host automation
    {
        m_settingsFlushPending = true;
        m_lastSettingsChange = now;
    }
    m_lastSettingsSnapshot = std::move(snapshot);

    // first change: immediately; while dragging: at most every 100 ms (faster leaves no time to refill and
    // turns dragging into near-silence); and once more 60 ms after the value settles
    if (m_settingsFlushPending && (now - m_lastSettingsFlush > 100.0 || now - m_lastSettingsChange >= 60.0))
    {
        m_settingsFlushPending = false;
        m_lastSettingsFlush = now;
        if (const auto pos = processor.tryGetPlaybackPosition(now))
            processor.seekPlayback(*pos);
    }
}

void PaulstretchpluginAudioProcessorEditor::updateWaveformAudioInfo()
{
    // use the FFT slider's live value (the parameter itself only changes when the slider is released)
    float fftpar = *processor.getFloatParameter(cpi_fftsize);
    if (auto* slid = m_parcomps[cpi_fftsize]->getSlider())
        fftpar = (float)slid->getValue();
    m_wavecomponent.setAudioInfo(processor.getSampleRateChecked(), processor.getStretchSource()->getLastSeekPos(),
        processor.getFFTSizeForParameter(fftpar));
}

void PaulstretchpluginAudioProcessorEditor::resetSpectralModule(int groupid)
{
    auto resetParam = [this](int index) {
        auto* par = processor.getParameters()[index];
        par->beginChangeGesture();
        par->setValueNotifyingHost(par->getDefaultValue());
        par->endChangeGesture();
    };
    if (groupid == RatiosGroup) {
        // the mixer's levels and ratios
        for (int i = cpi_octavesm2; i <= cpi_octaves2; ++i) resetParam(i);
        for (int i = cpi_octaves_extra1; i <= cpi_octaves_ratio7; ++i) resetParam(i);
        m_ratiomixeditor.repaint();
    }
    else if (groupid == FreeFilterGroup) {
        // the drawn curve back to its default shape, and the shift/scale/tilt/random settings
        processor.m_free_filter_envelope->ResetEnvelope();
        for (int i = cpi_freefilter_shiftx; i <= cpi_freefilter_randomy_amount; ++i) resetParam(i);
        m_free_filter_component.repaint();
    }
    processor.setDirty();
}

void PaulstretchpluginAudioProcessorEditor::showSpectralGroupTab(int groupid)
{
    // the Ratio mixer / Free filter rows open and close their editor in place
    if (auto it = m_pargroups.find(groupid); it != m_pargroups.end())
        it->second->setExpanded(!it->second->isExpanded());
}

std::vector<int> PaulstretchpluginAudioProcessorEditor::getSpectralOrderIds()
{
    std::vector<int> ids;
    for (auto& sp : processor.getStretchSource()->getSpectrumProcessOrder())
        ids.push_back((int)sp.m_index);
    return ids;
}

void PaulstretchpluginAudioProcessorEditor::setupSpectralGroupReordering(ParameterGroupComponent* group)
{
    group->setReorderable(true);
    group->ReorderDragStarted = [this, group](const MouseEvent& e) {
        m_dragGroupOffsetY = e.getEventRelativeTo(group).getPosition().y;
        group->setDragHighlighted(true);
    };
    group->ReorderDragged = [this, group](const MouseEvent& e) {
        dragSpectralGroup(group, e);
    };
    group->ReorderDragEnded = [group]() {
        group->setDragHighlighted(false);
    };
}

void PaulstretchpluginAudioProcessorEditor::dragSpectralGroup(ParameterGroupComponent* group, const MouseEvent& e)
{
    auto order = processor.getStretchSource()->getSpectrumProcessOrder();
    int cur = -1;
    for (int i = 0; i < (int)order.size(); ++i)
        if ((int)order[i].m_index == group->groupId)
            cur = i;
    if (cur < 0)
        return;

    auto groupAt = [&](int i) -> ParameterGroupComponent* {
        auto it = m_pargroups.find((int)order[i].m_index);
        return it != m_pargroups.end() ? it->second.get() : nullptr;
    };

    // centre of where the dragged row would be if it followed the mouse
    const int mousey = e.getEventRelativeTo(m_groupcontainer.get()).getPosition().y;
    const int centre = mousey - m_dragGroupOffsetY + group->getHeight() / 2;

    int target = cur;
    if (cur + 1 < (int)order.size()) {
        if (auto* below = groupAt(cur + 1); below && centre > below->getBounds().getCentreY())
            target = cur + 1;
    }
    if (target == cur && cur > 0) {
        if (auto* above = groupAt(cur - 1); above && centre < above->getBounds().getCentreY())
            target = cur - 1;
    }
    if (target == cur)
        return;

    std::swap(order[cur], order[target]);
    processor.getStretchSource()->setSpectrumProcessOrder(order);
    processor.setDirty();
    resized();
}

bool PaulstretchpluginAudioProcessorEditor::isSpectrumProcGroupEnabled(int groupid)
{
    auto order = processor.getStretchSource()->getSpectrumProcessOrder();
    for (int i=0; i < order.size(); ++i) {
        if (order[i].m_index == groupid) {
            return order[i].m_enabled->get();
        }
    }
    return false;
}

void PaulstretchpluginAudioProcessorEditor::setSpectrumProcGroupEnabled(int groupid, bool enabled)
{
    auto order = processor.getStretchSource()->getSpectrumProcessOrder();
    for (int i=0; i < order.size(); ++i) {
        if (order[i].m_index == groupid) {
            *(order[i].m_enabled) = enabled; //->setValueNotifyingHost(enabled ? 1.0f : 0.0f);
            return;
        }
    }
    return;
}



void PaulstretchpluginAudioProcessorEditor::updateFileNames()
{
    const auto source = processor.getAudioFile();
    const auto fileName = source.isLocalFile() ? source.getLocalFile().getFileName()
        : URL::removeEscapeChars(source.getFileName());
    const bool captured = fileName.isEmpty() && processor.getStretchSource()->isAudioBufferInputSource()
        && processor.m_thumb != nullptr && processor.m_thumb->getTotalLength() > 0.0;
    const String name = fileName.isNotEmpty() ? fileName : captured ? "Captured audio" : "No file loaded";
    if (source == m_displayed_source && name == m_input_filename.getText())
        return;

    m_displayed_source = source;
    m_input_filename.setText(name, dontSendNotification);
    m_output_filename.setText(fileName.isNotEmpty() || captured
        ? RenderSettingsComponent::suggestOutputFile(processor).getFileName() : String{}, dontSendNotification);
}

void PaulstretchpluginAudioProcessorEditor::showRenderDialog()
{
	// toggle: a second click on "Export" closes it
	if (m_renderOverlay) { closePanels(); return; }
	closePanels();

	auto settings = std::make_unique<RenderSettingsComponent>(&processor);
	settings->setTransparentBackground(true);
	m_renderSettings = settings.get();
	m_output_filename.setText(m_renderSettings->getSuggestedOutputFile().getFileName(), dontSendNotification);
	m_renderOverlay = std::make_unique<PanelOverlay>("Export", m_renderSettings, std::move(settings));
	auto* rs = m_renderSettings;
	m_renderOverlay->getContentHeight = [rs]() { return rs->getPreferredHeight(); };

	SafePointer<PaulstretchpluginAudioProcessorEditor> safeThis(this);
	auto close = [safeThis]() {
		// deferred: the panel may be in the middle of handling the click that closes it
		MessageManager::callAsync([safeThis]() { if (safeThis) safeThis->closePanels(); });
	};
	m_renderOverlay->onDismiss = close;
	m_renderSettings->onRenderStarted = close;

	addAndMakeVisible(m_renderOverlay.get());
	layoutPanels();
	m_renderOverlay->toFront(true);
	updatePanelButtons();
}

void PaulstretchpluginAudioProcessorEditor::closePanels(Component* except)
{
	if (m_renderOverlay && m_renderOverlay.get() != except) { m_renderOverlay.reset(); m_renderSettings = nullptr; }
	if (m_settingsOverlay && m_settingsOverlay.get() != except) m_settingsOverlay.reset();
	if (m_filechooser && m_filechooser.get() != except && m_filechooser->isVisible()) m_filechooser->setVisible(false);
	updatePanelButtons();
	if (except == nullptr && isShowing())
		grabKeyboardFocus(); // back to the editor, so Space plays/pauses again
}

void PaulstretchpluginAudioProcessorEditor::updatePanelButtons()
{
	m_import_button.setToggleState(m_filechooser && m_filechooser->isVisible(), dontSendNotification);
	m_render_button.setToggleState(m_renderOverlay != nullptr, dontSendNotification);
	m_settings_button.setToggleState(m_settingsOverlay != nullptr, dontSendNotification);
}

void PaulstretchpluginAudioProcessorEditor::layoutPanels()
{
	// panels cover the area below the top bar, each one under the button that opened it
	const auto area = getLocalBounds().withTrimmedTop(m_topBarBottom);
	const int panelw = jmin(area.getWidth(), jlimit(320, 580, roundToInt(area.getWidth() * 0.55f)));
	if (m_filechooser && m_filechooser->isVisible()) {
		m_filechooser->setBounds(area);
		m_filechooser->setPanelX(m_import_button.getX() - 8 - area.getX());
		m_filechooser->toFront(false);
	}
	if (m_renderOverlay) {
		m_renderOverlay->setBounds(area);
		m_renderOverlay->setPanelPlacement(m_render_button.getX() - 8, panelw);
		m_renderOverlay->toFront(false);
	}
	if (m_settingsOverlay) {
		const int w = jmin(area.getWidth(), 460);
		m_settingsOverlay->setBounds(area);
		m_settingsOverlay->setPanelPlacement(m_settings_button.getRight() + 8 - w, w); // right-aligned under Settings
		m_settingsOverlay->toFront(false);
	}
}

void PaulstretchpluginAudioProcessorEditor::showAudioSetup()
{
    if (showAudioSettingsDialog) {
        showAudioSettingsDialog(&m_settings_button, this);
    }
}

void PaulstretchpluginAudioProcessorEditor::showSettings(bool flag)
{
	// toggle: the same panel style as Input and Output, under the Settings button
	if (!flag || m_settingsOverlay) { if (m_settingsOverlay) closePanels(); return; }
	closePanels();

	if (!m_optionsView) {
		m_optionsView = std::make_unique<OptionsView>(processor, getAudioDeviceManager);
		m_optionsView->updateSliderSnap = [this]() { updateAllSliders(); };
		m_optionsView->addComponentListener(this);
	}
	// presize so the preferred height gets calculated
	m_optionsView->setBounds(0, 0, 440, 400);
	m_optionsView->updateState();

	m_settingsOverlay = std::make_unique<PanelOverlay>("Settings", m_optionsView.get());
	auto* ov = m_optionsView.get();
	m_settingsOverlay->getContentHeight = [ov]() { return ov->getPreferredContentBounds().getHeight(); };
	SafePointer<PaulstretchpluginAudioProcessorEditor> safeThis(this);
	m_settingsOverlay->onDismiss = [safeThis]() {
		MessageManager::callAsync([safeThis]() { if (safeThis) safeThis->closePanels(); });
	};
	addAndMakeVisible(m_settingsOverlay.get());
	layoutPanels();
	m_settingsOverlay->toFront(true);
	m_optionsView->grabInitialFocus();
	updatePanelButtons();
}

void PaulstretchpluginAudioProcessorEditor::componentParentHierarchyChanged (Component& component)
{
    if (&component == m_optionsView.get()) {
        if (component.getParentComponent() == nullptr) {
            DBG("setting parent changed: " << (uint64) component.getParentComponent());
            settingsClosedTimestamp = Time::getMillisecondCounter();
        }
    }
}



void PaulstretchpluginAudioProcessorEditor::updateAllSliders()
{
    for (auto& e : m_parcomps) {
        if (!e) continue;
        if (auto * slider = e->getSlider()) {
            slider->setSliderSnapsToMousePosition(processor.m_use_jumpsliders);
        }
    }

    m_free_filter_component.setSlidersSnap(processor.m_use_jumpsliders);
    m_ratiomixeditor.setSlidersSnap(processor.m_use_jumpsliders);;
}


void PaulstretchpluginAudioProcessorEditor::paint (Graphics& g)
{
    g.fillAll(Theme::canvas);
}

void PaulstretchpluginAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds();

    bounds.reduce(getWidth() >= 700 ? 8 : 4, 0);
    bounds.removeFromTop(8); // top padding, like the sides

    int w = bounds.getWidth();
    int rowheight = 24;
    int togglerowheight = 24;
    int buttonrowheight = 32;
    int minw = w / 3;
    int toggleminw = 90;
    int minh = 32;
    int buttminw = 36;
    int minitemw = 260;
    int margin = 1;

#if JUCE_IOS
    togglerowheight = 32;
    rowheight = 36;
    buttonrowheight = 40;
    minh = 40;
#endif

    DBG("Resized: " << getWidth() << " " << getHeight());

    processor.setLastPluginBounds(getLocalBounds());

    FlexBox mainbox;
    mainbox.flexDirection = FlexBox::Direction::column;


    FlexBox topbox;
    topbox.flexDirection = FlexBox::Direction::row;
    topbox.flexWrap = FlexBox::Wrap::wrap;
    topbox.alignContent = FlexBox::AlignContent::flexStart;

    const int inputButtonMinWidth = 80;
    const int outputButtonMinWidth = 84;
    const int recordWidth = 40;
    const int recordTimeWidth = 46;
    const int captionHeight = 18;
    const int fileSectionHeight = buttonrowheight + 2 + captionHeight;
    const int inputMinWidth = inputButtonMinWidth + recordWidth + 4;
    const int outputMinWidth = outputButtonMinWidth + recordWidth + recordTimeWidth + 4;

    FlexBox inputActions;
    inputActions.items.add(FlexItem(recordWidth, buttonrowheight, *m_parcomps[cpi_capture_trigger]).withMargin(1));
    inputActions.items.add(FlexItem(inputButtonMinWidth, buttonrowheight, m_import_button).withMargin(1).withFlex(1));

    FlexBox inputBox;
    inputBox.flexDirection = FlexBox::Direction::column;
    inputBox.items.add(FlexItem(inputMinWidth, buttonrowheight + 2, inputActions));
    // indent past the capture button so the name sits under "Input file", like the output name under its button
    inputBox.items.add(FlexItem(0, captionHeight, m_input_filename).withMargin({0, 6, 0, (float)(recordWidth + 2 + 6)}));

    FlexBox outputActions;
    outputActions.items.add(FlexItem(outputButtonMinWidth, buttonrowheight, m_render_button).withMargin(1).withFlex(1));
    outputActions.items.add(FlexItem(recordWidth, buttonrowheight, *m_recordingButton).withMargin(1));
    outputActions.items.add(FlexItem(recordTimeWidth, buttonrowheight, *m_fileRecordingLabel));

    FlexBox outputBox;
    outputBox.flexDirection = FlexBox::Direction::column;
    outputBox.items.add(FlexItem(outputMinWidth, buttonrowheight + 2, outputActions));
    outputBox.items.add(FlexItem(0, captionHeight, m_output_filename).withMargin({0, 6, 0, 6}));

    FlexBox fileBox;
    fileBox.items.add(FlexItem(inputMinWidth, fileSectionHeight, inputBox).withFlex(1));
    fileBox.items.add(FlexItem(outputMinWidth, fileSectionHeight, outputBox).withFlex(1).withMargin({0, 0, 0, 4}));
    topbox.items.add(FlexItem(inputMinWidth + outputMinWidth + 4, fileSectionHeight, fileBox).withFlex(2).withMaxWidth(520));

    topbox.items.add(FlexItem(4, 4));

    // middle controls: transport centred between the file buttons and the options, Prebuffer / Peak limiter /
    // Monitor input on the right next to Settings
    FlexBox middlebox;
    middlebox.flexDirection = FlexBox::Direction::row;
    middlebox.justifyContent = FlexBox::JustifyContent::flexStart; // transport left, options pushed right (next to Settings)
    middlebox.alignItems = FlexBox::AlignItems::flexStart; // everything top-aligned with the file buttons
    // these stay exactly button-row height at the top, level with the file buttons (never stretched to the tall transport)
    auto topRowItem = [&] (FlexItem item) {
        return item.withMargin(1).withMaxHeight((float)buttonrowheight).withAlignSelf(FlexItem::AlignSelf::flexStart);
    };
    // transport buttons, grouped tightly and as tall as the whole file section (button + file name line)
    const int transportw = 50;
    const int transporth = fileSectionHeight - 2;
    middlebox.items.add(FlexItem(14, 4).withFlex(1)); // equal flexible space on both sides centres the transport
    middlebox.items.add(FlexItem(transportw, transporth, *m_rewind_button).withMargin(1));
    middlebox.items.add(FlexItem(transportw, transporth, *m_parcomps[cpi_pause_enabled]).withMargin(1));
    middlebox.items.add(FlexItem(transportw, transporth, *m_parcomps[cpi_looping_enabled]).withMargin(1));
    middlebox.items.add(FlexItem(transportw, transporth, *m_parcomps[cpi_reverse]).withMargin(1)); // direction
    middlebox.items.add(FlexItem(transportw, transporth, *m_parcomps[cpi_freeze]).withMargin(1));
    // status messages live in the flexible space on the right of the transport (same flex as the left space)
    middlebox.items.add(topRowItem(FlexItem(14, buttonrowheight, m_info_label).withFlex(1)));
    middlebox.items.add(topRowItem(FlexItem(150, buttonrowheight, m_perfmeter))); // room for "Prebuffer · Very large"
    middlebox.items.add(topRowItem(FlexItem(116, buttonrowheight, *m_parcomps[cpi_peak_limiter])));
    middlebox.items.add(topRowItem(FlexItem(118, buttonrowheight, *m_parcomps[cpi_passthrough])));
    middlebox.items.add(FlexItem(6, 4)); // small gap before Settings
    // top-aligned at button-row height so it lines up with the Import/Render buttons, not their captions
    topbox.items.add(FlexItem(5 * (transportw + 2) + 28 + 152 + 118 + 120, fileSectionHeight, middlebox).withFlex(1).withAlignSelf(FlexItem::AlignSelf::flexStart));

    topbox.items.add(FlexItem(98, buttonrowheight, m_settings_button).withMargin(1)
        .withAlignSelf(FlexItem::AlignSelf::flexStart));

    topbox.performLayout(Rectangle<int>(0,0,w - 2*margin,400)); // test run to calculate actual used height
    float topboxBottom = 0.0f;
    for (const auto& item : topbox.items)
        topboxBottom = jmax(topboxBottom, item.currentBounds.getBottom() + item.margin.bottom);
    const int topboxh = roundToInt(topboxBottom);


    FlexBox togglesbox;
    togglesbox.flexDirection = FlexBox::Direction::row;
    togglesbox.flexWrap = FlexBox::Wrap::wrap;
    togglesbox.alignContent = FlexBox::AlignContent::flexStart;

    // (the transport buttons and Passthrough now live in the top bar; this row stays empty)

    int toggleh = 0;
    if (! togglesbox.items.isEmpty()) {
        togglesbox.performLayout(Rectangle<int>(0,0,w - 2*margin,400)); // test run to calculate actual used height
        toggleh = togglesbox.items.getLast().currentBounds.getBottom() + togglesbox.items.getLast().margin.bottom;
    }
    DBG("toggle h: " << toggleh);

    FlexBox volbox;
    volbox.flexDirection = FlexBox::Direction::row;
    volbox.flexWrap = FlexBox::Wrap::wrap;
    volbox.alignContent = FlexBox::AlignContent::flexStart;
    // volume row, with some breathing room above and below
    const FlexItem::Margin volMargin { 7.0f, (float)margin, 7.0f, (float)margin };
    volbox.items.add(FlexItem(minitemw*0.75f, rowheight, *m_parcomps[cpi_main_volume]).withMargin(volMargin).withFlex(1));
    volbox.items.add(FlexItem(150, rowheight, *m_parcomps[cpi_normalize_source]).withMargin(volMargin));
    volbox.items.add(FlexItem(205, rowheight, *m_parcomps[cpi_dry_wet]).withMargin(volMargin).withFlex(1));
    // (Num ins / Num outs moved to Settings > Options > Processing channels)

    volbox.performLayout(Rectangle<int>(0,0,w - 2*margin,400)); // test run to calculate actual used height
    int volh = volbox.items.getLast().currentBounds.getBottom() + volbox.items.getLast().margin.bottom;
    int stretchH = m_stretchgroup->getMinimumHeight(w - 2*margin);
    stretchH = jmax(stretchH, (int) (minh*1.1f));


    FlexBox groupsbox;
    groupsbox.flexDirection = FlexBox::Direction::column;

    // the rows only leave room for a scrollbar when they actually scroll, so all blocks share the same edges
    int scrollw = 0; // the rows viewport shows no scrollbar (see constructor), so nothing to reserve

    int gheight = 0;
    int groupmargin = 2;
    int groupw = w - 2*groupmargin - scrollw;
    // spectral module groups, one row each, top to bottom in processing order
    m_laidOutSpectralOrder = getSpectralOrderIds();
    for (int gid : m_laidOutSpectralOrder) {
        auto it = m_pargroups.find(gid);
        if (it == m_pargroups.end())
            continue;
        minh = it->second->getMinimumHeight(groupw);
        groupsbox.items.add(FlexItem(minw, minh, *it->second).withMargin(groupmargin));
        gheight += minh + 2*groupmargin;
    }

    minh = m_binauralgroup->getMinimumHeight(groupw);
    groupsbox.items.add(FlexItem(minw, minh, *m_binauralgroup).withMargin(groupmargin));
    gheight += minh + 2*groupmargin;

    minh = m_posgroup->getMinimumHeight(groupw);
    groupsbox.items.add(FlexItem(minw, minh, *m_posgroup).withMargin(groupmargin));
    gheight += minh + 2*groupmargin;



    /*
    for (const auto & group : m_pargroups) {
        int minheight = group.second->getMinimumHeight(w);
        groupsbox.items.add(FlexItem(minw, minheight, *(group.second)).withMargin(2));
        gheight += minheight + 4;
    }
     */

    DBG("group tot height: " << gheight);

    int useh = gheight;
    int vpminh = jmin(useh, 140);
    int tabminh = getHeight() > 500 ? 200 : 160;
#if JUCE_IOS
    const int controlsTabDepth = 36; // tab bar height, only shown when the controls get their own tab
#else
    const int controlsTabDepth = 26;
#endif

#if JUCE_IOS
    tabminh = getHeight() > 500 ? 234 : 170;
#endif


    mainbox.items.add(FlexItem(6, 2));



    auto reparentIfNecessary = [] (Component * comp, Component *newparent) {
        if (comp->getParentComponent() != newparent)
            newparent->addAndMakeVisible(comp);
    };

    std::function<void(FlexBox & box, Component *newparent)> reparentItemsIfNecessary;
    reparentItemsIfNecessary = [&reparentItemsIfNecessary,&reparentIfNecessary] (FlexBox & box, Component *newparent) {
        for (auto & item : box.items ) {
            if (item.associatedFlexBox) {
                reparentItemsIfNecessary(*item.associatedFlexBox, newparent);
            }
            else if (item.associatedComponent) {
                reparentIfNecessary(item.associatedComponent, newparent);
            }
        }
    };


    int totminh = vpminh + tabminh + topboxh + toggleh + volh + stretchH + 18;

    // height at which every control row is visible without scrolling, with a comfortable waveform area
    m_fitHeight = gheight + 4 + jmax(tabminh, 220) + topboxh + toggleh + volh + stretchH + 8 * margin + 40; // incl. top padding and the space above the waveform

    int shortthresh = vpminh + tabminh + topboxh + toggleh;
    int veryshortthresh = tabminh + topboxh + toggleh + 40;

    if (getHeight() < totminh) {
        // not enough vertical space, put the top items in the scrollable viewport
        // may have to reparent them
        reparentIfNecessary(m_stretchgroup.get(), m_groupcontainer.get());
        //reparentItemsIfNecessary(togglesbox, m_groupcontainer.get());
        reparentItemsIfNecessary(volbox, m_groupcontainer.get());

        groupsbox.items.insert(0, FlexItem(minw, stretchH, *m_stretchgroup).withMargin(groupmargin).withFlex(0));
        groupsbox.items.insert(0, FlexItem(minw, volh, volbox).withMargin(groupmargin).withFlex(0));
        //if (toggleh > 0) groupsbox.items.insert(0, FlexItem(minw, toggleh, togglesbox).withMargin(groupmargin).withFlex(0));

        useh += /*toggleh + */ volh + stretchH + 6*groupmargin;

        if (getHeight() < shortthresh) {
            // really not much space, put group scroll in a new tab
            if (m_wavefilter_tab.getNumTabs() <= 1) {
                m_wavefilter_tab.addTab("Controls", Theme::panel, m_groupviewport.get(), false);
                m_wavefilter_tab.setTabBarDepth(controlsTabDepth);
                m_wavefilter_tab.setCurrentTabIndex(1);
            }

            if (getHeight() < veryshortthresh) {

                reparentItemsIfNecessary(topbox, m_groupcontainer.get());
                reparentItemsIfNecessary(togglesbox, m_groupcontainer.get());

                if (toggleh > 0) groupsbox.items.insert(0, FlexItem(minw, toggleh, togglesbox).withMargin(groupmargin).withFlex(0));
                groupsbox.items.insert(0, FlexItem(minw, topboxh, topbox).withMargin(groupmargin).withFlex(0));

                useh += toggleh + topboxh + groupmargin*4;
            }
            else {
                reparentItemsIfNecessary(topbox, this);
                reparentItemsIfNecessary(togglesbox, this);

                mainbox.items.add(FlexItem(minw, topboxh, topbox).withMargin(margin).withFlex(0));
                if (toggleh > 0) mainbox.items.add(FlexItem(minw, toggleh, togglesbox).withMargin(margin).withFlex(0));

            }

            m_shortMode = true;
        } else {
            reparentItemsIfNecessary(topbox, this);
            reparentItemsIfNecessary(togglesbox, this);

            if (m_wavefilter_tab.getNumTabs() > 1) {
                // bring it back
                int currtab = m_wavefilter_tab.getCurrentTabIndex();
                m_wavefilter_tab.removeTab(1);
                m_wavefilter_tab.setTabBarDepth(0);
                if (currtab == 1) {
                    m_wavefilter_tab.setCurrentTabIndex(0);
                }
                addAndMakeVisible(m_groupviewport.get());
            }
            m_shortMode = false;

            mainbox.items.add(FlexItem(minw, topboxh, topbox).withMargin(margin).withFlex(0));
            if (toggleh > 0) mainbox.items.add(FlexItem(minw, toggleh, togglesbox).withMargin(margin).withFlex(0));

        }


    } else {
        m_shortMode = false;

        if (m_wavefilter_tab.getNumTabs() > 1) {
            // bring it back
            int currtab = m_wavefilter_tab.getCurrentTabIndex();
            m_wavefilter_tab.removeTab(1);
            m_wavefilter_tab.setTabBarDepth(0);
            if (currtab == 1) {
                m_wavefilter_tab.setCurrentTabIndex(0);
            }
            addAndMakeVisible(m_groupviewport.get());
        }

        // may have to reparent them
        reparentIfNecessary(m_groupviewport.get(), this);
        reparentIfNecessary(m_stretchgroup.get(), this);
        reparentItemsIfNecessary(volbox, this);
        reparentItemsIfNecessary(topbox, this);
        reparentItemsIfNecessary(togglesbox, this);

        // top bar and volume row share the rows' left/right edges (insets measured from the laid-out rows)
        const FlexItem::Margin rowEdges { (float)margin, (float)m_rowsInsetRight, (float)margin, (float)m_rowsInsetLeft };
        mainbox.items.add(FlexItem(minw, topboxh, topbox).withMargin(rowEdges).withFlex(0));
        if (toggleh > 0) mainbox.items.add(FlexItem(minw, toggleh, togglesbox).withMargin(margin).withFlex(0));

        mainbox.items.add(FlexItem(minw, volh, volbox).withMargin(rowEdges).withFlex(0));
        mainbox.items.add(FlexItem(6, 3));
        mainbox.items.add(FlexItem(minw, stretchH, *m_stretchgroup).withMargin(margin).withFlex(0));
    }

    mainbox.items.add(FlexItem(6, 3));


    if (!m_shortMode) {
        mainbox.items.add(FlexItem(w, vpminh, *m_groupviewport).withMargin(0).withFlex(1).withMaxHeight(useh + 4));

        mainbox.items.add(FlexItem(6, 12)); // space above the tabs, similar to the padding around the volume row
    }


    // the waveform card lines up with the control rows (2px in from the left, and clear of the rows' scrollbar on the right)
    mainbox.items.add(FlexItem(w, tabminh, m_wavefilter_tab).withMargin({ 0.0f, (float)(scrollw + groupmargin), 0.0f, (float)groupmargin }).withFlex(0.1));

    mainbox.items.add(FlexItem(6, 10)); // padding below the waveform

    mainbox.performLayout(bounds);

    if ( m_shortMode) {
        auto totgroupw = jmax(260, m_groupviewport->getWidth()) - scrollw;
        auto groupsbounds = Rectangle<int>(0, 0, totgroupw, useh);
        auto layoutbounds = groupsbounds.translated(2, 0).withWidth(totgroupw - 3);
        m_groupcontainer->setBounds(groupsbounds);
        groupsbox.performLayout(layoutbounds);
    }
    else {
        auto totgroupw = jmax(260, w) - scrollw;
        auto groupsbounds = Rectangle<int>(0, 0, totgroupw, useh);
        m_groupcontainer->setBounds(groupsbounds);
        groupsbox.performLayout(groupsbounds);

        // the Stretch row and the waveform card sit outside the rows viewport: give them exactly the rows'
        // left/right edges (taken from the laid-out rows, so they always match)
        // a real laid-out row (the bottom Loop/Sound row) converted to editor coordinates
        const auto rowBounds = getLocalArea(m_groupcontainer.get(), m_posgroup->getBounds());
        const int rowsLeft = rowBounds.getX(), rowsRight = rowBounds.getRight();
        if (m_stretchgroup->getParentComponent() == this)
            m_stretchgroup->setBounds(m_stretchgroup->getBounds().withLeft(rowsLeft).withRight(rowsRight));
        if (m_wavefilter_tab.getParentComponent() == this)
            m_wavefilter_tab.setBounds(m_wavefilter_tab.getBounds().withLeft(rowsLeft).withRight(rowsRight));

        // remember the rows' insets for the top bar and volume row; lay out once more if they changed
        const int insetL = jmax(0, rowsLeft - bounds.getX()), insetR = jmax(0, bounds.getRight() - rowsRight);
        if ((insetL != m_rowsInsetLeft || insetR != m_rowsInsetRight) && !m_inInsetRelayout)
        {
            m_rowsInsetLeft = insetL;
            m_rowsInsetRight = insetR;
            m_inInsetRelayout = true;
            resized();
            m_inInsetRelayout = false;
            return;
        }
    }

    // the "Open" button sits where the elapsed recording time is shown (same parent, in case the top bar got reparented)
    if (auto* labelParent = m_fileRecordingLabel->getParentComponent()) {
        if (m_openRecordingButton.getParentComponent() != labelParent)
            labelParent->addChildComponent(m_openRecordingButton);
        m_openRecordingButton.setBounds(m_fileRecordingLabel->getBounds().reduced(1, 4));
        m_openRecordingButton.toFront(false);
    }

    int zscrollh = 18;
#if JUCE_IOS
    zscrollh = 28;
#endif

    m_wavecomponent.setBounds(m_wave_container->getX(), 0, m_wave_container->getWidth(),
		m_wave_container->getHeight()-zscrollh-1);

	m_zs.setBounds(m_wave_container->getX(), m_wavecomponent.getBottom(), m_wave_container->getWidth(), zscrollh);

    // panels open just below the top bar (the bar stays visible and usable)
    m_topBarBottom = (m_input_filename.getParentComponent() == this) ? m_input_filename.getBottom() + 6 : 0;
    layoutPanels();

    if (m_shortMode) {
        m_groupcontainer->repaint();
    }

        
}

void PaulstretchpluginAudioProcessorEditor::timerCallback(int id)
{
	if (id == 1)
	{
        // give the editor keyboard focus once it is on screen, so Space works right after launch
        if (!m_initialFocusDone && isShowing()) {
            m_initialFocusDone = true;
            grabKeyboardFocus();
        }
        updateFileNames();
        if (!tooltipWindow && getParentComponent()) {
            Component* dw = this;
            if (dw) {
                tooltipWindow = std::make_unique<CustomTooltipWindow>(this, dw);
            }
        }

		for (int i = 0; i < m_parcomps.size(); ++i)
		{
			if (m_parcomps[i]!=nullptr)
				m_parcomps[i]->updateComponent();
		}
		m_free_filter_component.updateParameterComponents();
		if (processor.isInputRecordingEnabled())
		{
			m_wavecomponent.setRecordingPosition(processor.getInputRecordingPositionPercent());
		} else
			m_wavecomponent.setRecordingPosition(-1.0);
		updateWaveformAudioInfo();
		String infotext; 
		String waveinfotext;
		if (processor.m_show_technical_info)
		{
			double sr = processor.getStretchSource()->getInfileSamplerate();
			if (sr>0.0)
				waveinfotext += String(processor.getStretchSource()->getDiskReadSampleCount()/sr) + " seconds read from disk\n";
			waveinfotext += String(processor.m_prepare_count)+" prepareToPlay calls\n";
			waveinfotext += String(processor.getStretchSource()->m_param_change_count)+" parameter changes handled\n";
			waveinfotext += String(m_wavecomponent.m_image_init_count) + " waveform image inits\n" 
				+ String(m_wavecomponent.m_image_update_count) + " waveform image updates\n";
			m_wavecomponent.m_infotext = waveinfotext;
		}
		else
			m_wavecomponent.m_infotext = {};
		// FFT size and output length are shown on the waveform; this line only carries status messages
		if (m_last_err.isNotEmpty())
			infotext = m_last_err;
		if (processor.m_abnormal_output_samples > 0)
			infotext += " " + String(processor.m_abnormal_output_samples) + " invalid sample values";
		if (processor.isNonRealtime())
			infotext += " (offline rendering)";
		if (processor.m_playposinfo.isPlaying)
			infotext += " "+String(processor.m_playposinfo.timeInSeconds,1);
		if (processor.m_offline_render_state >= 0 && processor.m_offline_render_state <= 100)
		{
			if (processor.m_render_batch_count > 0)
				infotext += "Exporting " + String(processor.m_render_batch_index) + " of " + String(processor.m_render_batch_count) + "  ";
			infotext += String(processor.m_offline_render_state)+"%";
		}
		if (processor.m_capture_save_state == 1)
			infotext += "Saving captured audio...";
		m_info_label.setText(infotext.trim(), dontSendNotification);

        for (auto & group : m_pargroups) {
            group.second->updateParameterComponents();
        }

        const bool stretching = !processor.getBoolParameter(cpi_bypass_stretch)->get();
        m_stretchgroup->setToggleEnabled(stretching);
        m_parcomps[cpi_dry_wet]->setEnabled(stretching);

        m_binauralgroup->setToggleEnabled(*processor.getBoolParameter(cpi_binauralbeats));
        m_binauralgroup->updateParameterComponents();

        if (AudioParameterBool* enablepar = dynamic_cast<AudioParameterBool*>(processor.getBoolParameter(cpi_pause_enabled))) {
            m_perfmeter.enabled = !enablepar->get();
        }

        if (m_recordingButton) {
            m_recordingButton->setToggleState(processor.isRecordingToFile(), dontSendNotification);
        }

	}
	if (id == 5)
	{
		flushPrebufferOnSettingChanges(); // fast check, so setting changes are heard with minimal delay
		return;
	}
	if (id == 2)
	{
		m_wavecomponent.setTimeSelection(processor.getTimeSelection());
		if (processor.m_state_dirty)
		{
			//m_spec_order_ed.setSource(processor.getStretchSource());
			processor.m_state_dirty = false;
		}
	}
	if (id == 3)
	{
		processor.m_free_filter_envelope->updateMinMaxValues();
		m_free_filter_component.repaint();

        // order may change from outside (presets, state restore, host)
        if (getSpectralOrderIds() != m_laidOutSpectralOrder)
            resized();

        if (*processor.getBoolParameter(cpi_bypass_stretch)) {
            m_stretchgroup->replaceParameterComponent(m_parcomps[cpi_stretchamount].get(), m_parcomps[cpi_dryplayrate].get());
        } else {
            m_stretchgroup->replaceParameterComponent(m_parcomps[cpi_dryplayrate].get(), m_parcomps[cpi_stretchamount].get());
        }


        updateAllSliders();

        if (processor.isRecordingToFile() && m_fileRecordingLabel) {
            m_fileRecordingLabel->setText(secondsToString2(processor.getElapsedRecordTime(), false), dontSendNotification);
        }

		//m_parcomps[cpi_dryplayrate]->setVisible(*processor.getBoolParameter(cpi_bypass_stretch));
        //m_parcomps[cpi_stretchamount]->setVisible(!*processor.getBoolParameter(cpi_bypass_stretch));

        //if (m_wavefilter_tab.getCurrentTabIndex() != processor.m_cur_tab_index)
		//	m_wavefilter_tab.setCurrentTabIndex(processor.m_cur_tab_index, false);
	}
}

bool PaulstretchpluginAudioProcessorEditor::isInterestedInFileDrag(const StringArray & files)
{
	if (files.size() == 0)
		return false;
	File f(files[0]);
	String extension = f.getFileExtension().toLowerCase();
	if (processor.m_afm->getWildcardForAllFormats().containsIgnoreCase(extension))
		return true;
	return false;

}

void PaulstretchpluginAudioProcessorEditor::filesDropped(const StringArray & files, int x, int y)
{
	if (files.size() > 0)
	{
        File file(files[0]);
		URL url = URL(file);
		processor.setAudioFile(url);
		toFront(true);
	}
}

void PaulstretchpluginAudioProcessorEditor::urlOpened(const URL& url)
{
    DBG("Got URL: " << url.toString(false));
    std::unique_ptr<InputStream> wi (url.createInputStream (false));
    if (wi != nullptr)
    {
        DBG("Attempting to load after input stream create: " << url.toString(false));
        processor.setAudioFile(url);
    } 
    toFront(true);
}


bool PaulstretchpluginAudioProcessorEditor::keyPressed(const KeyPress & press)
{
	if (press == KeyPress::escapeKey && m_filechooser && m_filechooser->isVisible())
	{
		toggleFileBrowser();
		return true;
	}

	std::function<bool(void)> action;
	if (press == 'I')
		action = [this]() { m_import_button.onClick(); ; return true; };
    else if (press == KeyPress::spaceKey)
        action = [this]() {
            // starting with a selection present: play it from its beginning (the Play button resumes instead)
            auto* paused = processor.getBoolParameter(cpi_pause_enabled);
            const auto selection = processor.getTimeSelection();
            if (paused->get() && (selection.getStart() > 1.0e-6 || selection.getEnd() < 1.0 - 1.0e-6))
                processor.setPlayRangeAndSeek(selection, playStartFor(selection));
            toggleBool(paused);
            return true;
        };
	return action && action();
}

void PaulstretchpluginAudioProcessorEditor::toggleFileBrowser()
{
#if JUCE_IOS

    String curropendir = processor.m_propsfile->m_props_file->getValue("importfilefolder",
                                                                    File::getSpecialLocation(File::userDocumentsDirectory).getFullPathName());

    Component * parent = JUCEApplication::isStandaloneApp() ? nullptr : this;

    fileChooser.reset(new FileChooser("Choose an audio file to open...",
                    curropendir,
                    "*.wav;*.mp3;*.m4a;*.aif;*.aiff;*.caf;*.ogg;*.flac",
                    true, false, parent));


    fileChooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                     [this] (const FileChooser& chooser)
                     {
        auto results = chooser.getURLResults();
        if (results.size() > 0)
        {
            auto url = results.getReference (0);

            std::unique_ptr<InputStream> wi (url.createInputStream (false));
            if (wi != nullptr)
            {
                File file = url.getLocalFile();
                DBG("Attempting to load from: " << file.getFullPathName());

                //curropendir = file.getParentDirectory();
                processor.setAudioFile(url);
                processor.m_propsfile->m_props_file->setValue("importfilefolder", file.getParentDirectory().getFullPathName());
            }
        }
    });


#else
    if (m_filechooser == nullptr)
	{
		m_filechooser = std::make_unique<MyFileBrowserComponent>(processor);
		m_filechooser->onDismiss = [this] { toggleFileBrowser(); };
		addChildComponent(m_filechooser.get());
	}
	const bool show = !m_filechooser->isVisible();
	closePanels(m_filechooser.get()); // only one panel at a time
	m_filechooser->setVisible(show);
	if (show)
	{
		layoutPanels();
		m_filechooser->updateLastInputShortcut();
		m_filechooser->toFront(true);
	}
	else if (isShowing())
		grabKeyboardFocus(); // back to the editor, so Space plays/pauses again
	updatePanelButtons();
#endif
}


void PaulstretchpluginAudioProcessorEditor::showPopTip(const String & message, int timeoutMs, Component * target, int maxwidth)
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

void PaulstretchpluginAudioProcessorEditor::toggleOutputRecording()
{
    if (processor.isRecordingToFile()) {
        processor.stopRecordingToFile();

        m_recordingButton->setToggleState(false, dontSendNotification);
        //updateServerStatusLabel("Stopped Recording");

        String filepath;
#if (JUCE_IOS || JUCE_ANDROID)
        filepath = m_lastRecordedFile.getRelativePathFrom(File::getSpecialLocation (File::userDocumentsDirectory));
#else
        filepath = m_lastRecordedFile.getRelativePathFrom(File::getSpecialLocation (File::userHomeDirectory));
#endif
        showPopTip(TRANS("Finished recording to ") + filepath, 4000, m_recordingButton.get(), 130);

        m_recordingButton->setTooltip(TRANS("Last recorded file: ") + filepath);

        //mFileRecordingLabel->setText("Total: " + SonoUtility::durationToString(processor.getElapsedRecordTime(), true), dontSendNotification);
        m_fileRecordingLabel->setText("", dontSendNotification);
        m_openRecordingButton.setTooltip(TRANS("Open ") + filepath);
        m_openRecordingButton.setVisible(m_lastRecordedFile.existsAsFile());

        //Timer::callAfterDelay(200, []() {
        //    AccessibilityHandler::postAnnouncement(TRANS("Recording finished"), AccessibilityHandler::AnnouncementPriority::high);
        //});

    } else {

        SafePointer<PaulstretchpluginAudioProcessorEditor> safeThis (this);

        if (! RuntimePermissions::isGranted (RuntimePermissions::writeExternalStorage))
        {
            RuntimePermissions::request (RuntimePermissions::writeExternalStorage,
                                         [safeThis] (bool granted) mutable
                                         {
                if (granted)
                    safeThis->toggleOutputRecording();
            });
            return;
        }

        // create new timestamped filename
        String filename = "PaulXStretchSession" + String("_") + Time::getCurrentTime().formatted("%Y-%m-%d_%H.%M.%S");

        filename = File::createLegalFileName(filename);

        auto parentDir = File(processor.getDefaultRecordingDirectory());
        parentDir.createDirectory();

        File file (parentDir.getNonexistentChildFile (filename, ".flac"));

        if (processor.startRecordingToFile(file)) {
            //updateServerStatusLabel("Started recording...");
            m_lastRecordedFile = file;
            String filepath;

#if (JUCE_IOS || JUCE_ANDROID)
            //showPopTip(TRANS("Started recording output"), 2000, mRecordingButton.get());
#else
            //Timer::callAfterDelay(200, []() {
            //    AccessibilityHandler::postAnnouncement(TRANS("Started recording output"), AccessibilityHandler::AnnouncementPriority::high);
            //});
#endif


#if (JUCE_IOS || JUCE_ANDROID)
            filepath = m_lastRecordedFile.getRelativePathFrom(File::getSpecialLocation (File::userDocumentsDirectory));
#else
            filepath = m_lastRecordedFile.getRelativePathFrom(File::getSpecialLocation (File::userHomeDirectory));
#endif

            m_recordingButton->setTooltip(TRANS("Recording audio to: ") + filepath);
        }
        else {
            // show error starting record
            String lasterr = processor.getLastErrorMessage();
            showPopTip(lasterr, 0, m_recordingButton.get());
        }

        m_fileRecordingLabel->setText("", dontSendNotification);
        m_recordingButton->setToggleState(true, dontSendNotification);
        m_openRecordingButton.setVisible(false); // the elapsed time shows in this spot while recording

    }
}

///============================

WaveformComponent::WaveformComponent(AudioThumbnail* thumb, PaulstretchpluginAudioProcessor& processor)
	: m_processor(processor), m_sas(processor.getStretchSource())
{
	TimeSelectionChangedCallback = [](Range<double>, int) {};
#ifdef JUCE_MODULE_AVAILABLE_juce_opengl
	if (m_use_opengl == true)
		m_ogl.attachTo(*this);
#endif
	m_thumbnail = thumb;
	m_thumbnail->addChangeListener(this);
	setOpaque(false); // drawn as a rounded card; the corners show the editor background
}

WaveformComponent::~WaveformComponent()
{
#ifdef JUCE_MODULE_AVAILABLE_juce_opengl
	if (m_use_opengl == true)
		m_ogl.detach();
#endif
	m_thumbnail->removeChangeListener(this);
}

void WaveformComponent::changeListenerCallback(ChangeBroadcaster * /*cb*/)
{
	jassert(MessageManager::getInstance()->isThisTheMessageThread());
	m_image_dirty = true;
	//repaint();
}

void WaveformComponent::updateCachedImage()
{
	// waves only, on a transparent image: the background and selection highlight are painted underneath
	m_waveimage.clear(m_waveimage.getBounds());
	Graphics waveform(m_waveimage);
	waveform.setColour(Theme::accentTrack);
	const double duration = m_thumbnail->getTotalLength();
	const double t0 = duration * m_view_range.getStart(), t1 = duration * m_view_range.getEnd();
	// with "Normalize source" on, the drawing is scaled by the same gain so peaks reach (almost) the full height

	const auto ov = m_processor.getWaveOverview();
	if (ov != nullptr && !ov->mins.empty() && ov->lengthInSamples > 0)
	{
		// full-precision drawing from the float overview, one column per physical pixel
		const int W = m_waveimage.getWidth(), H = m_waveimage.getHeight();
		const int nch = (int)ov->mins.size();
		const int64 numBins = (int64)ov->mins[0].size();
		const double spb = ov->samplesPerBin;
		const double samplesPerPixel = (t1 - t0) * ov->sampleRate / jmax(1, W);
		const float laneH = (float)H / (float)nch;
		for (int x = 0; x < W; ++x)
		{
			const double sA = t0 * ov->sampleRate + x * samplesPerPixel;
			if (sA >= (double)ov->lengthInSamples)
				break;
			const int64 binA = jlimit<int64>(0, numBins - 1, (int64)std::floor(sA / spb));
			const int64 binB = jlimit<int64>(binA, numBins - 1, (int64)std::ceil((sA + samplesPerPixel) / spb) - 1);
			for (int ch = 0; ch < nch; ++ch)
			{
				float lo = ov->mins[(size_t)ch][(size_t)binA], hi = ov->maxs[(size_t)ch][(size_t)binA];
				for (int64 b = binA + 1; b <= binB; ++b)
				{
					lo = jmin(lo, ov->mins[(size_t)ch][(size_t)b]);
					hi = jmax(hi, ov->maxs[(size_t)ch][(size_t)b]);
				}
				const float half = laneH * 0.5f, centre = laneH * ch + half;
				const float y1 = jlimit(laneH * ch, laneH * (ch + 1), centre - hi * m_wave_gain * half);
				const float y2 = jlimit(laneH * ch, laneH * (ch + 1), centre - lo * m_wave_gain * half);
				waveform.fillRect(juce::Rectangle<float>((float)x, y1, 1.0f, jmax(1.0f, y2 - y1)));
			}
		}
	}
	else
	{
		// overview not ready yet: JUCE's thumbnail (drawn in logical coordinates, scaled to the image)
		waveform.addTransform(AffineTransform::scale(m_wave_scale));
		m_thumbnail->drawChannels(waveform, m_waveimage.getBounds().toFloat().transformedBy(AffineTransform::scale(1.0f / m_wave_scale)).toNearestInt(),
			t0, t1, m_wave_gain);
	}
	m_image_dirty = false;
	++m_image_update_count;
}

void WaveformComponent::paint(Graphics& g)
{
	jassert(GetFileCallback);
	// rounded card, like the control rows: everything is clipped to it
	{
		Path card;
		card.addRoundedRectangle(getLocalBounds().toFloat(), 6.0f);
		g.reduceClipRegion(card);
	}
	g.fillAll(waveformBackground());
	m_zoomOutBounds = {};
	m_clearButtons.clear();

	auto plot = getLocalBounds().withTrimmedTop(m_topmargin);

	g.setFont(13.0f);
	g.setColour(Theme::mutedText);
	const double duration = m_thumbnail != nullptr ? m_thumbnail->getTotalLength() : 0.0;
	if (duration < 0.01 || plot.isEmpty())
	{
		g.drawText("No file loaded", plot, Justification::centred);
		return;
	}

	// the waveform shows the level you hear: normalize gain plus Main volume
	const float waveGain = (float)Decibels::decibelsToGain(m_processor.getSourceNormalizeGainDb()
		+ m_processor.getFloatParameter(cpi_main_volume)->get());
	if (std::abs(waveGain - m_wave_gain) > 1.0e-4f)
	{
		m_wave_gain = waveGain; // volume/normalize changed or the source peak was measured: redraw at the new scale
		m_image_dirty = true;
	}
	// the cached image is rendered at the display's pixel density (crisp on high-DPI screens)
	const float scale = jmax(1.0f, Component::getApproximateScaleFactorForComponent(this));
	const int imgW = roundToInt(plot.getWidth() * scale), imgH = roundToInt(plot.getHeight() * scale);
	if (m_waveimage.getWidth() != imgW || m_waveimage.getHeight() != imgH)
	{
		m_wave_scale = scale;
		m_waveimage = Image(Image::ARGB, imgW, imgH, true);
		m_image_dirty = true;
		++m_image_init_count;
	}
	const auto ov = m_processor.getWaveOverview();
	if (ov.get() != m_drawn_overview)
	{
		m_drawn_overview = ov.get(); // the precise overview arrived (or a new file was loaded)
		m_image_dirty = true;
	}
	if (m_image_dirty)
		updateCachedImage();

	const int selectionStart = normalizedToViewX<int>(m_time_sel_start);
	const int selectionEnd = normalizedToViewX<int>(m_time_sel_end);
	// the other regions: like the selection, but fainter
	const auto regions = m_processor.getRegions();
	g.setColour(Theme::panel.withAlpha(0.55f));
	for (auto& r : regions)
	{
		const int x0 = normalizedToViewX<int>(r.getStart()), x1 = normalizedToViewX<int>(r.getEnd());
		g.fillRect(plot.getIntersection({ x0, plot.getY(), jmax(1, x1 - x0), plot.getHeight() }));
	}
	// the selected range is lighter than the (darker) waveform background
	if (selectionEnd > selectionStart && hasPartialSelection())
	{
		g.setColour(Theme::panel);
		g.fillRect(plot.getIntersection({ selectionStart, plot.getY(), selectionEnd - selectionStart, plot.getHeight() }));
	}
	g.drawImage(m_waveimage, plot.toFloat());

	// where the "x" that removes the selection goes: inside its top right corner; next to it when it is too narrow;
	// and when there is no room on the right, back inside if it fits, else to the left
	constexpr int clearSize = 22, numberWidth = 18, roomyWidth = 70;
	struct Placed { juce::Range<int> visible; int clearX; bool clearInside; int numberX; };
	const auto place = [&](int startX, int endX) -> std::optional<Placed>
	{
		const juce::Range<int> visible(jmax(plot.getX(), startX), jmax(plot.getX(), jmin(plot.getRight(), endX)));
		if (endX <= plot.getX() || startX >= plot.getRight())
			return std::nullopt; // scrolled out of view
		const bool fitsRight = visible.getEnd() + 3 + clearSize <= plot.getRight();
		const bool inside = visible.getLength() >= roomyWidth || (!fitsRight && visible.getLength() >= clearSize + 4);
		const int x = inside ? visible.getEnd() - clearSize - 2
			: fitsRight ? visible.getEnd() + 3
			: jmax(plot.getX(), visible.getStart() - 3 - clearSize);
		// the number mirrors the "x": inside the top left corner, else just outside on the left (beyond the "x" if
		// that is there too), and where there is no room on the left, on the other side of the "x" or inside
		const int leftOfAll = jmin(visible.getStart() - 1, x < visible.getStart() ? x : visible.getStart()) - numberWidth;
		const int numberX = visible.getLength() >= roomyWidth ? visible.getStart() + 4
			: leftOfAll >= plot.getX() ? leftOfAll
			: !inside && x >= visible.getEnd() ? x + clearSize
			: visible.getStart() + 2;
		return Placed { visible, x, inside, numberX };
	};
	const auto drawGrip = [&](const Placed& p, bool hover, Colour colour)
	{
		// no fill, just three dots (brighter on hover); hidden where the "x" needs the room
		if (p.visible.getLength() <= 24 || (p.clearInside && p.visible.getLength() < roomyWidth))
			return;
		g.setColour(colour.withAlpha(hover ? 1.0f : 0.6f));
		const float cx = (p.visible.getStart() + p.visible.getEnd()) * 0.5f, cy = plot.getY() + selectionHandleHeight * 0.5f;
		for (int k = -1; k <= 1; ++k)
			g.fillEllipse(cx + k * 6.0f - 1.5f, cy - 1.5f, 3.0f, 3.0f);
	};
	const bool activeHover = m_is_at_selection_drag_area && m_hover_region < 0;
	const auto activePlaced = hasPartialSelection() && selectionEnd > selectionStart
		? place(selectionStart, selectionEnd) : std::optional<Placed>();

	std::vector<std::pair<Placed, int>> placedRegions;
	for (int i = 0; i < (int)regions.size(); ++i)
	{
		const int x0 = normalizedToViewX<int>(regions[(size_t)i].getStart()), x1 = normalizedToViewX<int>(regions[(size_t)i].getEnd());
		if (const auto p = place(x0, x1))
		{
			placedRegions.push_back({ *p, i });
			const bool hover = m_is_at_selection_drag_area && m_hover_region == i;
			drawGrip(*p, hover, Theme::mutedText);
			g.setColour(Theme::panel.brighter(hover ? 0.6f : 0.25f));
			g.fillRect(x0, plot.getY(), 1, plot.getHeight());
			g.fillRect(x1 - 1, plot.getY(), 1, plot.getHeight());
		}
	}

	if (selectionEnd > selectionStart)
	{
		if (activePlaced)
			drawGrip(*activePlaced, activeHover, Theme::accent);
		// edges: a subtle shade just lighter than the selected area (brighter while the grab area is hovered)
		// edge lines only for a partial selection (a whole-file selection needs no markers at the view edges)
		if (hasPartialSelection())
		{
			g.setColour(Theme::panel.brighter(activeHover ? 0.9f : 0.45f));
			g.fillRect(selectionStart, plot.getY(), 1, plot.getHeight());
			g.fillRect(selectionEnd - 1, plot.getY(), 1, plot.getHeight());
		}
	}

	if (m_infotext.isNotEmpty())
	{
		const auto paintCachedRange = [&](Range<double> range, Colour colour)
		{
			const int start = normalizedToViewX<int>(range.getStart());
			const int end = normalizedToViewX<int>(range.getEnd());
			if (end > start)
			{
				g.setColour(colour);
				g.fillRect(plot.getIntersection({start, plot.getY(), end - start, plot.getHeight()}));
			}
		};
		paintCachedRange(m_file_cached.first, Theme::accent.withAlpha(0.16f));
		paintCachedRange(m_file_cached.second, Theme::text.withAlpha(0.10f));
		g.setColour(Theme::text);
		g.drawMultiLineText(m_infotext, 8, plot.getY() + 17, plot.getWidth() - 16);
	}

	if (m_playhead_position)
	{
		g.setColour(playheadColour()); // amber playhead, matching the FFT window it sits in
		g.fillRect(normalizedToViewX<float>(*m_playhead_position), (float)plot.getY(),
			1.0f, (float)plot.getHeight());
	}
	if (m_rec_pos >= 0.0)
	{
		g.setColour(Theme::recording);
		g.fillRect(normalizedToViewX<int>(m_rec_pos), plot.getY(), 1, plot.getHeight());
	}

	paintFFTWindow(g, plot, duration);
	if (m_playhead_position)
	{
		// draw the playhead again on top of the FFT band so it stays crisp
		g.setColour(playheadColour());
		g.fillRect(normalizedToViewX<float>(*m_playhead_position), (float)plot.getY(), 1.0f, (float)plot.getHeight());
	}
	paintFrequencyOverlay(g, plot);

	// durations: Source and Selection on the left, Output (what an export would produce) on the right
	const Font labelFont(11.0f), valueFont(13.0f);
	const int pillY = plot.getY() + 6; // same distance from the top as from the sides
	auto drawPill = [&](int x, bool fromRight, const String& label, const String& value, Colour valueColour) -> int
	{
		const int labelw = labelFont.getStringWidth(label);
		const int valuew = valueFont.getStringWidth(value);
		const int w = labelw + valuew + 6 + 14;
		const auto r = juce::Rectangle<int>(fromRight ? x - w : x, pillY, w, 18);
		g.setColour(Theme::well.withAlpha(0.75f));
		g.fillRoundedRectangle(r.toFloat(), 4.0f);
		g.setFont(labelFont);
		g.setColour(Theme::mutedText.withAlpha(0.8f));
		g.drawText(label, r.withTrimmedLeft(7).withWidth(labelw), Justification::centredLeft);
		g.setFont(valueFont);
		g.setColour(valueColour);
		g.drawText(value, r.withTrimmedLeft(7 + labelw + 6).withWidth(valuew + 1), Justification::centredLeft);
		return fromRight ? r.getX() : r.getRight();
	};

	int leftx = plot.getX() + 6;
	leftx = drawPill(leftx, false, "Source", secondsToString2(duration, false), Theme::text) + 4;

	const bool hasSelection = m_time_sel_start >= 0.0 && m_time_sel_end > m_time_sel_start;
	const double selLength = hasSelection ? (m_time_sel_end - m_time_sel_start) * duration : duration;
	if (hasSelection && selLength < duration - 0.001)
		leftx = drawPill(leftx, false, "Selection", secondsToString2(selLength, false), Theme::accent) + 4;

	// clickable "Zoom out" while the view shows only part of the file
	m_zoomOutBounds = {};
	if (m_view_range.getStart() > 1.0e-6 || m_view_range.getEnd() < 1.0 - 1.0e-6)
	{
		const String text = "Zoom out";
		const int w = valueFont.getStringWidth(text) + 16;
		m_zoomOutBounds = juce::Rectangle<int>(leftx, pillY, w, 18);
		g.setColour(Theme::raised.withAlpha(0.9f));
		g.fillRoundedRectangle(m_zoomOutBounds.toFloat(), 4.0f);
		g.setColour(Theme::border);
		g.drawRoundedRectangle(m_zoomOutBounds.toFloat().reduced(0.5f), 4.0f, 1.0f);
		g.setFont(valueFont);
		g.setColour(Theme::text);
		g.drawText(text, m_zoomOutBounds, Justification::centred);
	}

	const int leftLabelsEnd = m_zoomOutBounds.isEmpty() ? leftx : m_zoomOutBounds.getRight() + 4;
	int rightLabelsStart = plot.getRight();
	if (m_sas != nullptr && m_fft_size > 0)
	{
		// stretched length of the selection (or whole file), using the live FFT size so it updates while dragging
		const Range<double> range = hasSelection ? Range<double>(m_time_sel_start, m_time_sel_end) : Range<double>(0.0, 1.0);
		const double outlen = m_sas->getOutputDurationSecondsForRange(range, m_fft_size);
		if (outlen > 0.0)
			// teal when it is the stretched length of the selection (matches the Selection label), white for the whole file
			rightLabelsStart = drawPill(plot.getRight() - 6, true, "Output", secondsToString2(outlen, false),
				hasSelection && selLength < duration - 0.001 ? Theme::accent : Theme::text) - 4;
	}

	const auto drawClearButton = [&](const Placed& p, int region)
	{
		// level with the grip dots, or below the time labels where it would collide with them
		const bool underLabels = p.clearX < leftLabelsEnd || p.clearX + clearSize > rightLabelsStart;
		const juce::Rectangle<int> bounds(p.clearX, plot.getY() + (underLabels ? 28 : 2), clearSize, clearSize);
		const bool hover = isMouseOver() && bounds.contains(getMouseXYRelative());
		const auto circle = bounds.toFloat().reduced(3.0f);
		g.setColour(Theme::raised.withAlpha(hover ? 1.0f : 0.85f));
		g.fillEllipse(circle);
		g.setColour(hover ? Theme::text : Theme::mutedText);
		const auto cross = circle.reduced(5.0f);
		g.drawLine({ cross.getTopLeft(), cross.getBottomRight() }, 1.5f);
		g.drawLine({ cross.getBottomLeft(), cross.getTopRight() }, 1.5f);
		m_clearButtons.push_back({ bounds, region });
	};
	for (auto& [p, index] : placedRegions)
		drawClearButton(p, index);
	if (activePlaced)
		drawClearButton(*activePlaced, -1);
	std::reverse(m_clearButtons.begin(), m_clearButtons.end()); // the topmost (active) one is hit first

	// number the regions once there are several: the same numbers as the exported files
	if (regions.size() + (activePlaced || hasPartialSelection() ? 1 : 0) > 1)
	{
		const auto all = m_processor.getAllRegions();
		const auto drawNumber = [&](const Placed& p, Range<double> range, Colour colour)
		{
			const auto it = std::find_if(all.begin(), all.end(), [&](const Range<double>& r) {
				return std::abs(r.getStart() - range.getStart()) < 1.0e-4 && std::abs(r.getEnd() - range.getEnd()) < 1.0e-4; });
			if (it == all.end())
				return;
			// level with the "x" and the grip dots, or below the time labels where it would collide with them
			const bool underLabels = p.numberX < leftLabelsEnd || p.numberX + numberWidth > rightLabelsStart;
			g.setFont(Font(13.0f, Font::bold));
			g.setColour(colour);
			g.drawText(String((int)std::distance(all.begin(), it) + 1),
				juce::Rectangle<int>(p.numberX, plot.getY() + (underLabels ? 28 : 2), numberWidth, clearSize), Justification::centred);
		};
		for (auto& [p, index] : placedRegions)
			drawNumber(p, regions[(size_t)index], Theme::mutedText);
		if (activePlaced)
			drawNumber(*activePlaced, { m_time_sel_start, m_time_sel_end }, Theme::accent);
	}
}

void WaveformComponent::updateFrequencyOverlayState()
{
	const std::array<float, 7> pars {
		(float)m_processor.getIntParameter(cpi_numharmonics)->get(),
		m_processor.getFloatParameter(cpi_harmonicsfreq)->get(),
		m_processor.getFloatParameter(cpi_harmonicsbw)->get(),
		m_processor.getFloatParameter(cpi_filter_low)->get(),
		m_processor.getFloatParameter(cpi_filter_high)->get(),
		m_processor.getFloatParameter(cpi_frequencyshift)->get(),
		m_processor.getFloatParameter(cpi_pitchshift)->get() };

	if (m_freq_pars_init)
	{
		FreqFocus focus = FreqFocus::None;
		if (pars[0] != m_last_freq_pars[0] || pars[1] != m_last_freq_pars[1] || pars[2] != m_last_freq_pars[2])
			focus = FreqFocus::Harmonics;
		else if (pars[3] != m_last_freq_pars[3] || pars[4] != m_last_freq_pars[4])
			focus = FreqFocus::Filter;
		else if (pars[5] != m_last_freq_pars[5])
			focus = FreqFocus::FreqShift;
		else if (pars[6] != m_last_freq_pars[6])
			focus = FreqFocus::PitchShift;
		if (focus != FreqFocus::None)
		{
			m_freq_focus = focus;
			m_freq_overlay_until = Time::getMillisecondCounterHiRes() + 1800.0;
			repaint();
		}
	}
	m_last_freq_pars = pars;
	m_freq_pars_init = true;
}

void WaveformComponent::paintFrequencyOverlay(Graphics& g, juce::Rectangle<int> plot)
{
	const double now = Time::getMillisecondCounterHiRes();
	if (m_freq_focus == FreqFocus::None || now >= m_freq_overlay_until || plot.getHeight() < 60)
		return;
	const float fade = (float)jlimit(0.0, 1.0, (m_freq_overlay_until - now) / 400.0); // fade out over the last 400 ms

	// log frequency axis, 20 Hz at the bottom to 20 kHz at the top
	const float fmin = 20.0f, fmax = 20000.0f;
	const float top = (float)plot.getY() + 6.0f, bottom = (float)plot.getBottom() - 6.0f;
	auto yForFreq = [&](float f) {
		const float t = std::log(jlimit(fmin, fmax, f) / fmin) / std::log(fmax / fmin);
		return bottom - t * (bottom - top);
	};
	auto hzText = [](float f) {
		return f >= 1000.0f ? String(f / 1000.0f, f >= 10000.0f ? 0 : 1) + " kHz" : String(roundToInt(f)) + " Hz";
	};

	const int rulerW = 46;
	const auto ruler = juce::Rectangle<float>((float)plot.getRight() - rulerW, (float)plot.getY(), (float)rulerW, (float)plot.getHeight());
	const float left = (float)plot.getX(), right = ruler.getX();
	const Colour accent = Theme::accent;
	String caption;

	Graphics::ScopedSaveState state(g);
	g.reduceClipRegion(plot);

	switch (m_freq_focus)
	{
		case FreqFocus::Harmonics:
		{
			const int n = m_processor.getIntParameter(cpi_numharmonics)->get();
			const float f0 = jmax(10.0f, m_processor.getFloatParameter(cpi_harmonicsfreq)->get());
			const float bwCents = m_processor.getFloatParameter(cpi_harmonicsbw)->get();
			const float halfBw = std::pow(2.0f, bwCents / 2400.0f);
			for (int k = 1; k <= n; ++k)
			{
				const float f = f0 * k;
				if (f > fmax) break;
				const float y0 = yForFreq(f * halfBw), y1 = yForFreq(f / halfBw);
				const float h = jmax(1.0f, y1 - y0);
				g.setColour(accent.withAlpha((k == 1 ? 0.35f : 0.18f) * fade));
				g.fillRect(left, (y0 + y1) * 0.5f - h * 0.5f, right - left, h);
				g.setColour(accent.withAlpha(0.9f * fade));
				g.fillRect(right, (y0 + y1) * 0.5f - jmax(1.0f, h) * 0.5f, 10.0f, jmax(1.0f, h));
			}
			caption << "Harmonics  " << hzText(f0) << " x " << n << "  bw " << String(bwCents, 1) << " c";
			break;
		}
		case FreqFocus::Filter:
		{
			const float lo = m_processor.getFloatParameter(cpi_filter_low)->get();
			const float hi = m_processor.getFloatParameter(cpi_filter_high)->get();
			const float ylo = yForFreq(lo), yhi = yForFreq(hi);
			g.setColour(Theme::well.withAlpha(0.6f * fade));
			g.fillRect(left, ylo, right - left, (float)plot.getBottom() - ylo);   // removed lows
			g.fillRect(left, (float)plot.getY(), right - left, yhi - plot.getY()); // removed highs
			g.setColour(accent.withAlpha(0.8f * fade));
			g.fillRect(left, ylo - 0.5f, right - left + 10.0f, 1.0f);
			g.fillRect(left, yhi - 0.5f, right - left + 10.0f, 1.0f);
			caption << "Filter  " << hzText(lo) << " - " << hzText(hi);
			break;
		}
		case FreqFocus::FreqShift:
		case FreqFocus::PitchShift:
		{
			const bool pitch = m_freq_focus == FreqFocus::PitchShift;
			const float amount = m_processor.getFloatParameter(pitch ? cpi_pitchshift : cpi_frequencyshift)->get();
			// show how a few reference frequencies move
			for (float f : { 100.0f, 400.0f, 1600.0f, 6400.0f })
			{
				const float shifted = pitch ? f * std::pow(2.0f, amount / 12.0f) : f + amount;
				const float y0 = yForFreq(f);
				g.setColour(Theme::text.withAlpha(0.12f * fade)); // original frequency
				g.fillRect(left, y0 - 0.5f, right - left, 1.0f);
				if (shifted <= 1.0f) continue; // shifted below 0 Hz: nothing left to draw
				const float y1 = yForFreq(shifted);
				g.setColour(Theme::text.withAlpha(0.35f * fade)); // where it moves to
				g.fillRect(left, y1 - 0.5f, right - left, 1.0f);
				g.drawArrow({ right + 5.0f, y0, right + 5.0f, y1 }, 1.5f, 6.0f, 6.0f);
			}
			caption << (pitch ? "Pitch shift  " : "Frequency shift  ")
			        << (amount > 0 ? "+" : "") << (pitch ? String(amount, 1) + " st" : String(roundToInt(amount)) + " Hz");
			break;
		}
		case FreqFocus::None: break;
	}

	// ruler on the right edge
	g.setColour(Theme::well.withAlpha(0.65f * fade));
	g.fillRect(ruler.withTrimmedLeft(14.0f));
	g.setFont(10.0f);
	for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
	{
		const float y = yForFreq(f);
		const bool major = f == 100.0f || f == 1000.0f || f == 10000.0f;
		g.setColour(Theme::mutedText.withAlpha((major ? 0.9f : 0.5f) * fade));
		g.fillRect(ruler.getX() + 14.0f, y - 0.5f, major ? 6.0f : 3.0f, 1.0f);
		if (major)
			g.drawText(f >= 1000.0f ? String(roundToInt(f / 1000.0f)) + "k" : String(roundToInt(f)),
			           juce::Rectangle<float>(ruler.getX() + 21.0f, y - 7.0f, rulerW - 22.0f, 14.0f), Justification::centredLeft);
	}

	// caption at the bottom left
	g.setFont(12.0f);
	const int capw = g.getCurrentFont().getStringWidth(caption) + 12;
	const auto capBounds = juce::Rectangle<int>(plot.getX() + 6, plot.getBottom() - 24, capw, 18);
	g.setColour(Theme::well.withAlpha(0.8f * fade));
	g.fillRoundedRectangle(capBounds.toFloat(), 4.0f);
	g.setColour(accent.withAlpha(fade));
	g.drawText(caption, capBounds, Justification::centred);
}

void WaveformComponent::paintFFTWindow(Graphics& g, juce::Rectangle<int> plot, double duration)
{
	if (m_fft_size <= 0 || m_sas == nullptr)
		return;
	const double insr = m_sas->getInfileSamplerate();
	if (insr <= 0.0)
		return;

	const bool frozen = m_processor.getBoolParameter(cpi_freeze)->get();
	const double now = Time::getMillisecondCounterHiRes();
	const bool adjustingSmear = now < m_smear_adjust_until;
	const bool adjusting = now < m_fft_adjust_until || adjustingSmear;
	const bool playing = m_playhead_position.has_value();
	if (!frozen && !adjusting && !playing)
		return;
	const float smear = jlimit(0.0f, 1.0f, 0.01f * m_processor.getFloatParameter(cpi_smear)->get());

	// centre on the playhead, or on the start of the play range when stopped
	double centre = playing ? *m_playhead_position : jmax(0.0, m_time_sel_start);
	const double windowSeconds = m_fft_size / insr;
	const double halfWidth = 0.5 * windowSeconds / duration;
	// sub-pixel positions (not rounded to whole pixels), so the band moves smoothly with the playhead
	float x0 = normalizedToViewX<float>(centre - halfWidth);
	float x1 = normalizedToViewX<float>(centre + halfWidth);
	if (x1 - x0 < 3.0f) { const float c = (x0 + x1) * 0.5f; x0 = c - 1.5f; x1 = c + 1.5f; }
	const auto area = plot.toFloat().getIntersection({ x0, (float)plot.getY(), x1 - x0, (float)plot.getHeight() });

	// FFT window and smear share one colour and strength: the window is a solid block, and the smear
	// continues from its edges as a fade (after a 1 px gap), up to one window width each side at 100%.
	// Constant strength, so nothing changes between dragging and after release.
	const Colour colour = frozen ? Theme::freeze : Theme::fftWindow;
	const float bandAlpha = frozen ? 0.24f : 0.20f;

	if (smear > 0.005f)
	{
		const float gap = 0.0f; // the smear fade joins the window directly (a gap reads as dark border lines)
		const float spread = smear * jmax(6.0f, x1 - x0);
		const float top = (float)plot.getY(), h = (float)plot.getHeight();
		const float lx = x0 - gap, rx = x1 + gap;
		Graphics::ScopedSaveState state(g);
		g.reduceClipRegion(plot);
		ColourGradient left(colour.withAlpha(0.0f), lx - spread, 0.0f,
		                    colour.withAlpha(bandAlpha), lx, 0.0f, false);
		g.setGradientFill(left);
		g.fillRect(juce::Rectangle<float>(lx - spread, top, spread, h));
		ColourGradient right(colour.withAlpha(bandAlpha), rx, 0.0f,
		                     colour.withAlpha(0.0f), rx + spread, 0.0f, false);
		g.setGradientFill(right);
		g.fillRect(juce::Rectangle<float>(rx, top, spread, h));
	}

	g.setColour(colour.withAlpha(bandAlpha + 0.08f)); // the window itself a touch stronger than where the smear starts
	g.fillRect(area);

	if (frozen || adjusting)
	{
		String label = frozen ? "Frozen  " : "";
		label << "FFT " << m_fft_size << "  " << roundToInt(windowSeconds * 1000.0) << " ms";
		label << "  Smear " << roundToInt(smear * 100.0f) << "%";
		g.setFont(12.0f);
		const int labelw = g.getCurrentFont().getStringWidth(label) + 10;
		int lx = jlimit(plot.getX() + 2, jmax(plot.getX() + 2, plot.getRight() - labelw - 2), roundToInt((x0 + x1) * 0.5f) - labelw / 2);
		const auto labelBounds = juce::Rectangle<int>(lx, plot.getBottom() - 22, labelw, 18);
		g.setColour(Theme::well.withAlpha(0.8f));
		g.fillRoundedRectangle(labelBounds.toFloat(), 4.0f);
		g.setColour(adjustingSmear ? Theme::smear : colour);
		g.drawText(label, labelBounds, Justification::centred);
	}
}

void WaveformComponent::timerCallback()
{
	if (!isShowing())
	{
		m_playhead_position.reset();
		return;
	}

	const double now = Time::getMillisecondCounterHiRes();
	const auto previousPosition = m_playhead_position;
	if (const auto target = m_processor.tryGetPlaybackPosition(now))
	{
		// The audio position arrives in bursts (block by block), which makes the playhead and FFT band jitter.
		// Glide the displayed position toward it; jump straight there for seeks and loop wraps.
		const double viewLen = jmax(1.0e-9, m_view_range.getLength());
		if (!m_playhead_position || std::abs(*target - *m_playhead_position) > 0.03 * viewLen)
			m_playhead_position = target;
		else
			m_playhead_position = *m_playhead_position + (*target - *m_playhead_position) * 0.35;
	}

	// Refresh the waveform and its other overlays at their existing cadence.
	if (now >= m_next_waveform_refresh)
	{
		m_next_waveform_refresh = now + 100.0;
		if (m_infotext.isNotEmpty())
		{
			const ScopedTryLock lock(*m_sas->getMutex());
			if (lock.isLocked())
				m_file_cached = m_sas->getFileCachedRangesNormalized();
		}
		repaint();
		return;
	}

	if (m_playhead_position != previousPosition)
	{
		// the FFT window overlay travels with the playhead, so the whole view needs repainting
		repaint();
	}
}

void WaveformComponent::setFileCachedRange(std::pair<Range<double>, Range<double>> rng)
{
	m_file_cached = rng;
}

void WaveformComponent::setTimerEnabled(bool b)
{
	if (b == true)
		startTimerHz(60);
	else
		stopTimer();
}

void WaveformComponent::setViewRange(Range<double> rng)
{
	m_view_range = rng;
	m_waveimage = Image();
	repaint();
}


void WaveformComponent::seekToClick(double pos)
{
	if (SeekCallback)
	{
		SeekCallback(pos);
		m_last_startpos = pos;
	}
}

const WaveformComponent::ClearButton* WaveformComponent::clearButtonAt(juce::Point<int> pos) const
{
	for (auto& b : m_clearButtons)
		if (b.bounds.contains(pos))
			return &b;
	return nullptr;
}

int WaveformComponent::regionAt(int x)
{
	const auto regions = m_processor.getRegions();
	const int tolerance = 5; // the edges can be grabbed from just outside
	for (int i = 0; i < (int)regions.size(); ++i)
		if (x >= normalizedToViewX<int>(regions[(size_t)i].getStart()) - tolerance
			&& x <= normalizedToViewX<int>(regions[(size_t)i].getEnd()) + tolerance)
			return i;
	return -1;
}

void WaveformComponent::activateRegion(int index)
{
	auto regions = m_processor.getRegions();
	if (index < 0 || index >= (int)regions.size())
		return;
	const auto region = regions[(size_t)index];
	regions.erase(regions.begin() + index);
	if (hasPartialSelection())
		regions.push_back({ m_time_sel_start, m_time_sel_end });
	m_processor.setRegions(std::move(regions));
	m_time_sel_start = region.getStart();
	m_time_sel_end = region.getEnd();
	TimeSelectionChangedCallback(region, 2);
	repaint();
}

void WaveformComponent::stashActiveSelection()
{
	auto regions = m_processor.getRegions();
	regions.push_back({ m_time_sel_start, m_time_sel_end });
	m_processor.setRegions(std::move(regions));
	m_processor.setDirty();
}

void WaveformComponent::mouseDown(const MouseEvent & e)
{
	m_pending_region = -1;
	m_press_outside = false;
	if (e.getNumberOfClicks() <= 1)
		m_button_gesture = false; // a quick second click still belongs to the button that was clicked first
	if (const auto* clear = clearButtonAt(e.getPosition()))
	{
		m_button_gesture = true;
		m_zoomOutClicked = true;
		m_didseek = true; // makes mouseDrag ignore this gesture
		if (clear->region < 0)
		{
			// remove the active selection (the whole file is in play again, from the current position)
			m_time_sel_start = 0.0;
			m_time_sel_end = 1.0;
			TimeSelectionChangedCallback({ 0.0, 1.0 }, 1);
		}
		else
		{
			auto regions = m_processor.getRegions();
			if (clear->region < (int)regions.size())
				regions.erase(regions.begin() + clear->region);
			m_processor.setRegions(std::move(regions));
			m_processor.setDirty();
		}
		m_clearButtons.clear(); // stale until the next paint
		repaint();
		return;
	}
	if (!m_zoomOutBounds.isEmpty() && m_zoomOutBounds.contains(e.getPosition()))
	{
		// "Zoom out" label: show the whole file
		m_button_gesture = true;
		m_zoomOutClicked = true;
		m_didseek = true; // makes mouseDrag ignore this gesture
		setViewRange({ 0.0, 1.0 });
		if (ViewRangeChangedCallback)
			ViewRangeChangedCallback({ 0.0, 1.0 });
		return;
	}
	m_mousedown = true;
	m_lock_timesel_set = true;
    m_timedrag_started = false;

	double pos = viewXToNormalized(e.x);
	if (e.mods.isCommandDown())
	{
		seekToClick(pos);
		m_didseek = true;
	}
	else
	{
		m_time_sel_drag_target = getTimeSelectionEdge(e.x, e.y);
		m_drag_time_start = pos;
		const bool inActive = hasPartialSelection() && pos >= m_time_sel_start && pos <= m_time_sel_end;
		const bool onActive = inActive || (hasPartialSelection() && m_time_sel_drag_target != 0);
		if (!onActive)
		{
			m_pending_region = regionAt(e.x);
			if (m_pending_region >= 0)
			{
				const auto region = m_processor.getRegions()[(size_t)m_pending_region];
				m_time_sel_drag_target = getEdgeAt(region, e.x, e.y);
				m_is_at_selection_drag_area = m_time_sel_drag_target == 0 && e.y < m_topmargin + selectionHandleHeight;
			}
			else
				m_press_outside = hasPartialSelection();
		}
	}

	repaint();
}

void WaveformComponent::mouseUp(const MouseEvent & e)
{
	if (m_zoomOutClicked)
	{
		m_zoomOutClicked = false;
		m_didseek = false;
		return;
	}
	const int pressedRegion = m_pending_region;
	m_pending_region = -1;
	m_press_outside = false;
	if (m_didchangetimeselection)
	{
		TimeSelectionChangedCallback(Range<double>(m_time_sel_start, m_time_sel_end), 1);
		m_didchangetimeselection = false;
	}
	else if (m_button_gesture)
	{
		// second click of a double-click on a button that is gone now
	}
	else if (pressedRegion >= 0 && !m_didseek)
	{
		// a click on another region makes it the active selection and plays it from there
		activateRegion(pressedRegion);
		seekToClick(jlimit(m_time_sel_start, m_time_sel_end, viewXToNormalized(e.x)));
	}
    // a plain click anywhere seeks, except on the selection's grab area or its edges (meant for dragging)
    else if (!m_didseek && !m_is_at_selection_drag_area
             && !(m_time_sel_drag_target != 0 && hasPartialSelection())) {
        seekToClick(jlimit(0.0, 1.0, viewXToNormalized(e.x)));
    }

    m_is_dragging_selection = false;
    m_lock_timesel_set = false;
    m_mousedown = false;
    m_didseek = false;
    m_timedrag_started = false;
}

void WaveformComponent::mouseDrag(const MouseEvent & e)
{
	if (m_didseek == true)
		return;

    int dragthresh = 3;
#if JUCE_IOS
    dragthresh = 6;
#endif

    if (!m_timedrag_started && abs(e.getDistanceFromDragStartX()) > dragthresh) {
        m_timedrag_started = true;
        // dragging another region makes it active first; drawing outside keeps the current selection as a region
        if (m_pending_region >= 0)
            activateRegion(m_pending_region);
        else if (m_press_outside)
            stashActiveSelection();
        m_pending_region = -1;
        m_press_outside = false;
    }

    if (!m_timedrag_started) return;

	if (m_time_sel_drag_target == 0 && !m_is_at_selection_drag_area && m_is_dragging_selection==false)
	{
		m_time_sel_start = m_drag_time_start;
		m_time_sel_end = viewXToNormalized(e.x);
	}
	double curlen = m_time_sel_end - m_time_sel_start;
	if (m_time_sel_drag_target == 0 && m_is_at_selection_drag_area)
	{
		m_is_dragging_selection = true;
		double diff = m_drag_time_start - viewXToNormalized(e.x);
		m_time_sel_start = jlimit<double>(0.0, 1.0-curlen, m_time_sel_start - diff);
		m_time_sel_end = jlimit<double>(curlen, 1.0, m_time_sel_end - diff);
		m_drag_time_start -= diff;
	}
	curlen = m_time_sel_end - m_time_sel_start;
	
    if (m_time_sel_drag_target == 1)
	{
		m_time_sel_start = viewXToNormalized(e.x);
    }
	if (m_time_sel_drag_target == 2)
	{
		m_time_sel_end = viewXToNormalized(e.x);
    }
	if (m_time_sel_start > m_time_sel_end)
	{
		std::swap(m_time_sel_start, m_time_sel_end);
		if (m_time_sel_drag_target == 1)
			m_time_sel_drag_target = 2;
		else if (m_time_sel_drag_target == 2)
			m_time_sel_drag_target = 1;
	}
	m_time_sel_start = jlimit(0.0, 1.0, m_time_sel_start);
	m_time_sel_end = jlimit(0.0, 1.0, m_time_sel_end);

	if (TimeSelectionChangedCallback)
	{
		if (m_time_sel_end>m_time_sel_start)
			TimeSelectionChangedCallback(Range<double>(m_time_sel_start, m_time_sel_end), 0);
		else
			TimeSelectionChangedCallback(Range<double>(0.0, 1.0), 0);
	}
	m_didchangetimeselection = true;
	repaint();
}

void WaveformComponent::mouseMove(const MouseEvent & e)
{
	if (clearButtonAt(e.getPosition()) != nullptr)
	{
		m_is_at_selection_drag_area = false;
		setMouseCursor(MouseCursor::PointingHandCursor);
		return;
	}
	if (!m_zoomOutBounds.isEmpty() && m_zoomOutBounds.contains(e.getPosition()))
	{
		setMouseCursor(MouseCursor::PointingHandCursor);
		return;
	}
	m_time_sel_drag_target = getTimeSelectionEdge(e.x, e.y);
	// the handle bar along the top of a partial selection moves the whole selection
	const bool wasAtHandle = m_is_at_selection_drag_area;
	const int previousHover = m_hover_region;
	m_hover_region = -1;
	const double pos = viewXToNormalized(e.x);
	const bool inActive = hasPartialSelection() && pos >= m_time_sel_start && pos <= m_time_sel_end;
	if (!inActive && !(hasPartialSelection() && m_time_sel_drag_target != 0))
		m_hover_region = regionAt(e.x); // the active selection wins where they overlap
	if (m_hover_region >= 0)
	{
		const auto region = m_processor.getRegions()[(size_t)m_hover_region];
		m_time_sel_drag_target = getEdgeAt(region, e.x, e.y);
	}
	m_is_at_selection_drag_area = (inActive || m_hover_region >= 0) && m_time_sel_drag_target == 0
		&& e.y < m_topmargin + selectionHandleHeight;
	if (wasAtHandle != m_is_at_selection_drag_area || previousHover != m_hover_region)
		repaint();
	if (m_is_at_selection_drag_area)
		setMouseCursor(MouseCursor::DraggingHandCursor);
	else if (m_time_sel_drag_target == 0)
		setMouseCursor(MouseCursor::NormalCursor);
	else
		setMouseCursor(MouseCursor::LeftRightResizeCursor);
}

void WaveformComponent::mouseDoubleClick(const MouseEvent & e)
{
	if (m_button_gesture)
		return; // on one of the waveform's own buttons
	// on a selection (the first click already made it the active one): play it from its beginning, or from its end
	// in reverse. Elsewhere: play from here; the clicks themselves already moved playback. Selections are left alone.
	const double pos = viewXToNormalized(e.x);
	const bool onSelection = hasPartialSelection()
		&& (m_time_sel_drag_target != 0 || (pos >= m_time_sel_start && pos <= m_time_sel_end));
	if (onSelection)
		seekToClick(m_processor.getBoolParameter(cpi_reverse)->get() ? m_time_sel_end : m_time_sel_start);
	*m_processor.getBoolParameter(cpi_pause_enabled) = false;
}

void WaveformComponent::mouseWheelMove(const MouseEvent & e, const MouseWheelDetails & wd)
{
    double width = getWidth();
	double normt = viewXToNormalized(e.x);
	double curlen = m_view_range.getLength();
    double zoomFactor = 1.0 - curlen;

    double newfact = jlimit(0.0, 1.0, zoomFactor + wd.deltaY);
    double xratio = e.x / width;
    auto newScale = jmax (0.001, 1.0 * (1.0 - jlimit (0.0, 0.99, newfact)));

    double t0 = normt - newScale * xratio;
    double t1 = normt + newScale * (1.0 - xratio);

    if (abs(wd.deltaX) > 0.0) {
        auto deltax = 0.15f * wd.deltaX;
        double old_len = t1 - t0;
        t0 = (jlimit(0.0, 1.0 - old_len, t0 + deltax));
        t1 = (jlimit(old_len, t0 + old_len, t1 + deltax));
    }


    t0 = jlimit(0.0,1.0, t0);
    t1 = jlimit(0.0,1.0, t1);

    DBG("normt: " << normt << " posratio: " << xratio << " curlen: " << curlen << " t0: " << t0 << " t1: " << t1 << " delta: " << wd.deltaY);

    jassert(t1 > t0);
	m_view_range = { t0,t1 };

	//m_view_range = m_view_range.constrainRange({ 0.0, 1.0 });
	jassert(m_view_range.getStart() >= 0.0 && m_view_range.getEnd() <= 1.0);
	jassert(m_view_range.getLength() > 0.001);
	if (ViewRangeChangedCallback)
		ViewRangeChangedCallback(m_view_range);
	m_image_dirty = true;
	repaint();

}

void WaveformComponent::mouseMagnify (const MouseEvent& e, float scaleFactor)
{
#if 0
    double width = getWidth();
    double normt = viewXToNormalized(e.x);
    double curlen = m_view_range.getLength();
    double zoomFactor = 1.0 - curlen;

    double newfact = jlimit(0.0, 1.0, zoomFactor + scaleFactor);
    double xratio = e.x / width;
    auto newScale = jmax (0.001, 1.0 * (1.0 - jlimit (0.0, 0.99, newfact)));

    double t0 = normt - newScale * xratio;
    double t1 = normt + newScale * (1.0 - xratio);

    t0 = jlimit(0.0,1.0, t0);
    t1 = jlimit(0.0,1.0, t1);

    DBG("MAG normt: " << normt << " posratio: " << xratio << " curlen: " << curlen << " t0: " << t0 << " t1: " << t1 << " mscale: " << scaleFactor);

    jassert(t1 > t0);
    m_view_range = { t0,t1 };

    //m_view_range = m_view_range.constrainRange({ 0.0, 1.0 });
    jassert(m_view_range.getStart() >= 0.0 && m_view_range.getEnd() <= 1.0);
    jassert(m_view_range.getLength() > 0.001);
    if (ViewRangeChangedCallback)
        ViewRangeChangedCallback(m_view_range);
    m_image_dirty = true;
    repaint();
#endif
}

void WaveformComponent::setAudioInfo(double sr, double seekpos, int fftsize)
{
	if (m_fft_size != 0 && fftsize != m_fft_size)
	{
		m_fft_adjust_until = Time::getMillisecondCounterHiRes() + 1500.0;
		repaint();
	}
	const float smear = m_processor.getFloatParameter(cpi_smear)->get();
	if (m_last_smear >= 0.0f && smear != m_last_smear)
	{
		m_smear_adjust_until = Time::getMillisecondCounterHiRes() + 1500.0;
		repaint();
	}
	m_last_smear = smear;
	updateFrequencyOverlayState();
	m_sr = sr;
	m_fft_size = fftsize;
	m_last_startpos = seekpos;
}

Range<double> WaveformComponent::getTimeSelection()
{
	if (m_time_sel_start >= 0.0 && m_time_sel_end>m_time_sel_start + 0.001)
		return { m_time_sel_start, m_time_sel_end };
	return { 0.0, 1.0 };
}

void WaveformComponent::setTimeSelection(Range<double> rng)
{
	if (m_lock_timesel_set == true)
		return;
	if (rng.isEmpty())
		rng = { -1.0,1.0 };
	m_time_sel_start = rng.getStart();
	m_time_sel_end = rng.getEnd();
	repaint();
}

int WaveformComponent::getTimeSelectionEdge(int x, int y)
{
	return getEdgeAt({ m_time_sel_start, jmax(m_time_sel_start, m_time_sel_end) }, x, y);
}

int WaveformComponent::getEdgeAt(Range<double> range, int x, int y)
{
    int touchradius = 5;
#if JUCE_IOS
    touchradius = 10;
#endif
	int xcorleft = (int)jmap<double>(range.getStart(), m_view_range.getStart(), m_view_range.getEnd(), 0, getWidth());
	int xcorright = (int)jmap<double>(range.getEnd(), m_view_range.getStart(), m_view_range.getEnd(), 0, getWidth());
	if (juce::Rectangle<int>(xcorleft - touchradius, m_topmargin, 2*touchradius, getHeight() - m_topmargin).contains(x, y))
		return 1;
	if (juce::Rectangle<int>(xcorright - touchradius, m_topmargin, 2*touchradius, getHeight() - m_topmargin).contains(x, y))
		return 2;
	return 0;
}

SpectralVisualizer::SpectralVisualizer()
{
	m_img = Image(Image::RGB, 500, 200, true);
}

void SpectralVisualizer::setState(const ProcessParameters & pars, int nfreqs, double samplerate)
{
	double t0 = Time::getMillisecondCounterHiRes();
	double hz = 440.0;
	int numharmonics = 40;
	double scaler = 1.0 / numharmonics;
	if (m_img.getWidth()!=getWidth() || m_img.getHeight()!=getHeight())
		m_img = Image(Image::RGB, getWidth(), getHeight(), true);
	if (m_nfreqs == 0 || nfreqs != m_nfreqs)
	{
		m_nfreqs = nfreqs;
		m_insamples = std::vector<REALTYPE>(nfreqs * 2);
		m_freqs1 = std::vector<REALTYPE>(nfreqs);
		m_freqs2 = std::vector<REALTYPE>(nfreqs);
		m_freqs3 = std::vector<REALTYPE>(nfreqs);
		m_fft = std::make_unique<FFT>(nfreqs*2);
		std::fill(m_insamples.begin(), m_insamples.end(), 0.0f);
		for (int i = 0; i < nfreqs; ++i)
		{
			for (int j = 0; j < numharmonics; ++j)
			{
				double oscgain = 1.0 - (1.0 / numharmonics)*j;
				m_insamples[i] += scaler * oscgain * sin(2 * c_PI / samplerate * i* (hz + hz * j));
			}
		}
	}
	
	//std::fill(m_freqs1.begin(), m_freqs1.end(), 0.0f);
	//std::fill(m_freqs2.begin(), m_freqs2.end(), 0.0f);
	//std::fill(m_freqs3.begin(), m_freqs3.end(), 0.0f);
	//std::fill(m_fft->freq.begin(), m_fft->freq.end(), 0.0f);
	for (int i = 0; i < nfreqs; ++i)
	{
		m_fft->smp[i] = m_insamples[i];
	}
	m_fft->applywindow(W_HAMMING);
	m_fft->smp2freq();
	double ratio = pow(2.0f, pars.pitch_shift.cents / 1200.0f);
	spectrum_do_pitch_shift(pars, nfreqs, m_fft->freq.data(), m_freqs2.data(), ratio);
	spectrum_do_freq_shift(pars, nfreqs, samplerate, m_freqs2.data(), m_freqs1.data());
	spectrum_do_compressor(pars, nfreqs, m_freqs1.data(), m_freqs2.data());
	spectrum_spread(nfreqs, samplerate, m_freqs3, m_freqs2.data(), m_freqs1.data(), pars.spread.bandwidth);
	//if (pars.harmonics.enabled)
	//	spectrum_do_harmonics(pars, m_freqs3, nfreqs, samplerate, m_freqs1.data(), m_freqs2.data());
	//else spectrum_copy(nfreqs, m_freqs1.data(), m_freqs2.data());
	Graphics g(m_img);
	g.fillAll(Colours::black);
	g.setColour(Colours::white);
	for (int i = 0; i < nfreqs; ++i)
	{
		double binfreq = (samplerate / 2 / nfreqs)*i;
		double xcor = jmap<double>(binfreq, 0.0, samplerate / 2.0, 0.0, getWidth());
		double ycor = getHeight()- jmap<double>(m_freqs2[i], 0.0, nfreqs/128, 0.0, getHeight());
		ycor = jlimit<double>(0.0, getHeight(), ycor);
		g.drawLine(xcor, getHeight(), xcor, ycor, 1.0);
	}
	double t1 = Time::getMillisecondCounterHiRes();
	m_elapsed = t1 - t0;
	repaint();
}

void SpectralVisualizer::paint(Graphics & g)
{
	g.drawImage(m_img, 0, 0, getWidth(), getHeight(), 0, 0, m_img.getWidth(), m_img.getHeight());
	g.setColour(Colours::yellow);
	g.drawText(String(m_elapsed, 1)+" ms", 1, 1, getWidth(), 30, Justification::topLeft);
}


ParameterComponent::ParameterComponent(AudioProcessorParameter * par, bool notifyOnlyOnRelease, bool useDrawableToggle)
: m_par(par)
{
	addAndMakeVisible(&m_label);
	m_labeldefcolor = m_label.findColour(Label::textColourId);
	m_label.setText(par->getName(50), dontSendNotification);
    m_label.setJustificationType(Justification::centredRight);
    m_label.setFont(16.0f);
    m_label.setMinimumHorizontalScale(1.0f); // never squash text horizontally (it looked like a different font)
    {
        // shorter names for long parameters; the row they sit in already says which module they belong to
        static const std::map<String, String> shortNames {
            { "Binaural Beats Power", "Binaural power" }, { "Binaural Beats Freq", "Binaural freq" },
            { "BinauralBeats Freq", "Binaural freq" },
            { "Harmonics base freq", "Base freq" }, { "Harmonics bandwidth", "Bandwidth" },
            { "Tonal vs Noise BW", "Tonal vs noise" }, { "Tonal vs Noise preserve", "Preserve" },
            { "Gaussian harmonics", "Gaussian" }, { "Frequency spread", "Spread" },
            { "Loop xfade length", "Loop xfade" }, { "Tame resonances", "Tame" },
            { "Free filter shift X", "Shift X" }, { "Free filter shift Y", "Shift Y" },
            { "Free filter scale Y", "Scale Y" }, { "Free filter tilt Y", "Tilt Y" },
        };
        if (auto it = shortNames.find(par->getName(50)); it != shortNames.end())
        {
            m_label.setText(it->second, dontSendNotification);
            m_label.setTooltip(par->getName(50) + " - double-click to reset to default");
        }
    }
    m_label.addMouseListener(this, false); // double-click on the label resets the parameter
    if (m_label.getTooltip().isEmpty()) // shortened names already have a tooltip with the full name
        m_label.setTooltip("Double-click to reset to default");

	AudioParameterFloat* floatpar = dynamic_cast<AudioParameterFloat*>(par);
	if (floatpar)
	{
		m_slider = XenUtils::makeAddAndMakeVisible<MySlider>(*this,&floatpar->range);
		m_notify_only_on_release = notifyOnlyOnRelease;
		m_slider->setRange(floatpar->range.start, floatpar->range.end, floatpar->range.interval);
		m_slider->setValue(*floatpar, dontSendNotification);
        m_slider->setTextBoxStyle(Slider::TextBoxLeft, false, 60, 34);
		m_slider->addListener(this);
		m_slider->setDoubleClickReturnValue(true, floatpar->range.convertFrom0to1(par->getDefaultValue()));
        m_slider->setViewportIgnoreDragFlag(true);
        m_slider->setScrollWheelEnabled(false);
        m_slider->setTitle(floatpar->getName(50));

	}
	AudioParameterInt* intpar = dynamic_cast<AudioParameterInt*>(par);
	if (intpar)
	{
		m_slider = XenUtils::makeAddAndMakeVisible<MySlider>(*this);
		m_notify_only_on_release = notifyOnlyOnRelease;
		m_slider->setRange(intpar->getRange().getStart(), intpar->getRange().getEnd(), 1.0);
		m_slider->setValue(*intpar, dontSendNotification);
        m_slider->setTextBoxStyle(Slider::TextBoxLeft, false, 60, 34);
		m_slider->addListener(this);
        m_slider->setViewportIgnoreDragFlag(true);
        m_slider->setDoubleClickReturnValue(true, intpar->convertFrom0to1(par->getDefaultValue()));
        m_slider->setScrollWheelEnabled(false);
        m_slider->setTitle(intpar->getName(50));
	}
	AudioParameterChoice* choicepar = dynamic_cast<AudioParameterChoice*>(par);
	if (choicepar)
	{
        m_combobox = XenUtils::makeAddAndMakeVisible<ComboBox>(*this);
        m_combobox->addItemList(choicepar->getAllValueStrings(), 1);
        m_combobox->setTitle(choicepar->getName(50));
        m_combobox->addListener(this);
    }
	AudioParameterBool* boolpar = dynamic_cast<AudioParameterBool*>(par);
	if (boolpar)
	{
        if (useDrawableToggle) {
            m_drawtogglebut = std::make_unique<DrawableButton>("but", DrawableButton::ImageFitted);
            m_drawtogglebut->setToggleState(*boolpar, dontSendNotification);
            m_drawtogglebut->addListener(this);
            m_drawtogglebut->setTitle(par->getName(50));
            m_drawtogglebut->setTooltip(par->getName(50));
            m_drawtogglebut->setClickingTogglesState(true);
            m_drawtogglebut->setColour(TextButton::buttonColourId, Colours::transparentBlack);
            m_drawtogglebut->setColour(TextButton::buttonOnColourId, Colours::transparentBlack);
            m_drawtogglebut->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
            m_drawtogglebut->setColour(DrawableButton::backgroundOnColourId, Colours::transparentBlack);

            addAndMakeVisible(m_drawtogglebut.get());
        }
        else {
            m_togglebut = std::make_unique<ToggleButton>();
            m_togglebut->setToggleState(*boolpar, dontSendNotification);
            m_togglebut->addListener(this);
            m_togglebut->setButtonText(par->getName(50));
            addAndMakeVisible(m_togglebut.get());
        }
	}
	// buttons and dropdowns don't keep keyboard focus after a click, so Space still reaches the editor (play/pause)
	for (Component* c : std::initializer_list<Component*>{ m_togglebut.get(), m_drawtogglebut.get(), m_combobox.get() })
		if (c != nullptr) {
			c->setWantsKeyboardFocus(false);
			c->setMouseClickGrabsKeyboardFocus(false);
		}
}

void ParameterComponent::resized()
{
    int h = getHeight();
	if (m_slider)
	{
        int smallWidthThresh = 280;
        int medWidthThresh = 350;
#if JUCE_IOS
        smallWidthThresh = 360;
        medWidthThresh = 420;
#endif

		//int labw = 200;
        int labw = 120;
        if (m_fixedLabelWidth > 0) {
            // set by the group so value boxes line up across rows; never take more than half the control
            labw = jmin(m_fixedLabelWidth, getWidth() / 2);
        }
        else if (getWidth() < smallWidthThresh) {
            labw = 60;
        }
        else if (getWidth() < medWidthThresh) {
            labw = 100;
        }
        m_label.setFont(Font(labw < 80 ? 12.0f : labw < 110 ? 14.0f : 16.0f, m_labelBold ? Font::bold : Font::plain));
		m_label.setBounds(0, 0, labw, h);
		m_slider->setBounds(m_label.getRight() + 1, 0, getWidth() - 2 - m_label.getWidth(), h);

        m_slider->setMouseDragSensitivity(jmax(128, m_slider->getWidth() - m_slider->getTextBoxWidth()));
	}
    else if (m_togglebut) {
		m_togglebut->setBounds(1, 0, getWidth() - 1, h);
    }
    else if (m_drawtogglebut) {
        m_drawtogglebut->setBounds(1, 0, getWidth() - 1, h);
    }
    else if (m_combobox) {
        m_combobox->setBounds(1, 0, getWidth() - 1, h);
    }

}

void ParameterComponent::sliderValueChanged(Slider * slid)
{
	if (m_notify_only_on_release == true)
		return;
	AudioParameterFloat* floatpar = dynamic_cast<AudioParameterFloat*>(m_par);
	if (floatpar != nullptr)
		*floatpar = slid->getValue();
	AudioParameterInt* intpar = dynamic_cast<AudioParameterInt*>(m_par);
	if (intpar != nullptr)
		*intpar = slid->getValue();
}

void ParameterComponent::sliderDragStarted(Slider * slid)
{
	m_dragging = true;
}

void ParameterComponent::sliderDragEnded(Slider * slid)
{
	m_dragging = false;
	if (m_notify_only_on_release == false)
		return;
	AudioParameterFloat* floatpar = dynamic_cast<AudioParameterFloat*>(m_par);
	if (floatpar != nullptr)
		*floatpar = slid->getValue();
	AudioParameterInt* intpar = dynamic_cast<AudioParameterInt*>(m_par);
	if (intpar != nullptr)
		*intpar = slid->getValue();
}

void ParameterComponent::comboBoxChanged (ComboBox* comboBoxThatHasChanged)
{
    AudioParameterChoice* choicepar = dynamic_cast<AudioParameterChoice*>(m_par);
    if (choicepar) {
        choicepar->setValueNotifyingHost(choicepar->convertTo0to1(m_combobox->getSelectedItemIndex()));
    }
}


void ParameterComponent::buttonClicked(Button * but)
{
	AudioParameterBool* boolpar = dynamic_cast<AudioParameterBool*>(m_par);
	if (m_togglebut != nullptr)
	{
		if (m_togglebut->getToggleState()!=*boolpar)
			*boolpar = m_togglebut->getToggleState();
	}
    else if (m_drawtogglebut != nullptr)
    {
        if (m_drawtogglebut->getToggleState() != *boolpar)
            *boolpar = m_drawtogglebut->getToggleState();
    }
}

void ParameterComponent::updateComponent()
{
	AudioParameterFloat* floatpar = dynamic_cast<AudioParameterFloat*>(m_par);
	if (floatpar != nullptr && m_slider != nullptr && m_dragging == false && (float)m_slider->getValue() != *floatpar)
	{
		m_slider->setValue(*floatpar, dontSendNotification);
	}
	AudioParameterInt* intpar = dynamic_cast<AudioParameterInt*>(m_par);
	if (intpar != nullptr && m_slider != nullptr && m_dragging == false && (int)m_slider->getValue() != *intpar)
	{
		m_slider->setValue(*intpar, dontSendNotification);
	}
    AudioParameterChoice* choicepar = dynamic_cast<AudioParameterChoice*>(m_par);
    if (choicepar != nullptr && m_combobox != nullptr && m_combobox->getSelectedItemIndex() != choicepar->getIndex())
    {
        m_combobox->setSelectedItemIndex(choicepar->getIndex(), dontSendNotification);
    }

    AudioParameterBool* boolpar = dynamic_cast<AudioParameterBool*>(m_par);
    if (boolpar!=nullptr) {
        if ( m_togglebut != nullptr)
        {
            if (m_togglebut->getToggleState() != *boolpar)
                m_togglebut->setToggleState(*boolpar, dontSendNotification);
        }
        else if ( m_drawtogglebut != nullptr)
        {
            if (m_drawtogglebut->getToggleState() != *boolpar)
                m_drawtogglebut->setToggleState(*boolpar, dontSendNotification);
        }
    }
}

void ParameterComponent::setAccentColour(Colour c)
{
	m_labeldefcolor = c;
	m_label.setColour(Label::textColourId, c);
	if (m_slider)
	{
		m_slider->setColour(Slider::thumbColourId, c);
		m_slider->setColour(Slider::trackColourId, c.darker(0.55f));
	}
}

void ParameterComponent::resetToDefault()
{
	if (m_par == nullptr)
		return;
	m_par->beginChangeGesture();
	m_par->setValueNotifyingHost(m_par->getDefaultValue());
	m_par->endChangeGesture();
	updateComponent();
}

void ParameterComponent::mouseDoubleClick(const MouseEvent& e)
{
	// the label, or the control's own background next to it (e.g. the gap between label and slider)
	if (e.eventComponent == &m_label || e.eventComponent == this)
		resetToDefault();
}

void ParameterComponent::setHighLighted(bool b)
{
	if (b == false)
	{
		m_label.setColour(Label::textColourId, m_labeldefcolor);
		if (m_togglebut)
			m_togglebut->setColour(ToggleButton::textColourId, m_labeldefcolor);
        //else if (m_drawtogglebut)
        //    m_drawtogglebut->setColour(ToggleButton::textColourId, m_labeldefcolor);
	}
	else
	{
		m_label.setColour(Label::textColourId, Theme::accent);
		if (m_togglebut)
			m_togglebut->setColour(ToggleButton::textColourId, Theme::accent);
        //else if (m_drawtogglebut)
        //    m_drawtogglebut->setColour(ToggleButton::textColourId, Colours::yellow);
	}
}

MySlider::MySlider(NormalisableRange<float>* range) : m_range(range)
{
}

double MySlider::proportionOfLengthToValue(double x)
{
	if (m_range)
		return m_range->convertFrom0to1(x);
	return Slider::proportionOfLengthToValue(x);
}

double MySlider::valueToProportionOfLength(double x)
{
	if (m_range)
		return m_range->convertTo0to1(x);
	return Slider::valueToProportionOfLength(x);
}

PerfMeterComponent::PerfMeterComponent(PaulstretchpluginAudioProcessor* p)
	: m_proc(p)
{
	setMouseCursor(MouseCursor::PointingHandCursor);
	setTooltip("Prebuffer amount - click to change");
	startTimer(30);
}

void PerfMeterComponent::paint(Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(Theme::well);
    g.fillRoundedRectangle(bounds, 5.0f);

    const auto fill = bounds.withWidth(bounds.getWidth() * (float)jlimit(0.0, 1.0, m_proc->getPreBufferingPercent()));
    g.setColour(enabled ? Theme::accentPanel : Theme::raised);
    g.fillRoundedRectangle(fill, 5.0f);
    // same hover/press overlay as the buttons, to show it's clickable
    if (isMouseOver(true)) {
        g.setColour(Colour::fromFloatRGBA(0.8f, 0.8f, 0.8f, isMouseButtonDown() ? 0.3f : 0.08f));
        g.fillRoundedRectangle(bounds, 5.0f);
    }
    g.setColour(Theme::border);
    g.drawRoundedRectangle(bounds, 5.0f, 1.0f);

    g.setColour(enabled ? Theme::text : Theme::text.withAlpha(0.7f));
    g.setFont(12.0f);
    // show the selected amount (same names as the menu)
    String amount;
    switch (m_proc->getPreBufferAmount())
    {
        case 1: amount = "Small"; break;
        case 2: amount = "Medium"; break;
        case 3: amount = "Large"; break;
        case 4: amount = "Very large"; break;
        case 5: amount = "Huge"; break;
        default: break;
    }
    g.drawText(amount.isNotEmpty() ? "Prebuffer " + String(CharPointer_UTF8("\xc2\xb7")) + " " + amount : String("No prebuffer"),
               getLocalBounds(), Justification::centred);
}

void PerfMeterComponent::mouseDown(const MouseEvent & ev)
{
	PopupMenu bufferingmenu;
	int curbufamount = m_proc->getPreBufferAmount();
	bufferingmenu.addItem(100, "None (risky)", true, curbufamount == -1);
	bufferingmenu.addItem(101, "Small (lower latency)", true, curbufamount == 1);
	bufferingmenu.addItem(102, "Medium", true, curbufamount == 2);
	bufferingmenu.addItem(103, "Large", true, curbufamount == 3);
	bufferingmenu.addItem(104, "Very large", true, curbufamount == 4);
	bufferingmenu.addItem(105, "Huge", true, curbufamount == 5);

    auto opts = PopupMenu::Options().withTargetComponent(this);
    if (!JUCEApplicationBase::isStandaloneApp()) {
        if (auto * editor = findParentComponentOfClass<PaulstretchpluginAudioProcessorEditor>()) {
            opts = opts.withParentComponent(editor);
        }
    }
#if JUCE_IOS
    opts = opts.withStandardItemHeight(34);
#endif

    bufferingmenu.showMenuAsync(opts, [this](int r) {
        if (r >= 100 && r < 200)
        {
            if (r == 100)
                m_proc->m_use_backgroundbuffering = false;
            if (r > 100)
                m_proc->setPreBufferAmount(r - 100);
        }
    });
}

void PerfMeterComponent::timerCallback()
{
	repaint();
}

void zoom_scrollbar::mouseDown(const MouseEvent &e)
{
    auto ha = get_hot_area(e.x, e.y);
	m_drag_start_x = e.x;

    m_handle_off_x = 0;

    if (ha == ha_left_edge) {
        m_handle_off_x = e.x - m_therange.getStart() * getWidth();
    }
    else if (ha == ha_right_edge) {
        m_handle_off_x = e.x - m_therange.getEnd() * getWidth();
    }
}

void zoom_scrollbar::mouseDoubleClick (const MouseEvent&)
{
    // reset
    m_therange.setStart(0.0);
    m_therange.setEnd(1.0);
    repaint();

    if (RangeChanged)
        RangeChanged(m_therange);
}


void zoom_scrollbar::mouseMove(const MouseEvent &e)
{
	auto ha = get_hot_area(e.x, e.y);
	if (ha == ha_left_edge || m_hot_area == ha_right_edge)
		setMouseCursor(MouseCursor::LeftRightResizeCursor);
	else
		setMouseCursor(MouseCursor::NormalCursor);
	if (ha != m_hot_area)
	{
		m_hot_area = ha;
		repaint();
	}
}

void zoom_scrollbar::mouseDrag(const MouseEvent &e)
{
	if (m_hot_area == ha_left_edge)
	{
		double new_left_edge = 1.0 / getWidth()*(e.x - m_handle_off_x);
		m_therange.setStart(jlimit(0.0, m_therange.getEnd() - 0.01, new_left_edge));
		repaint();
	}
	else if (m_hot_area == ha_right_edge)
	{
        double new_right_edge = 1.0 / getWidth()*(e.x - m_handle_off_x);
		m_therange.setEnd(jlimit(m_therange.getStart() + 0.01, 1.0, new_right_edge));
		repaint();
	}
	else if (m_hot_area == ha_handle || m_hot_area == ha_none)
	{
		double delta = 1.0 / getWidth()*(e.x - m_drag_start_x);
		//double old_start = m_start;
		//double old_end = m_end;
		double old_len = m_therange.getLength();
		m_therange.setStart(jlimit(0.0, 1.0 - old_len, m_therange.getStart() + delta));
		m_therange.setEnd(jlimit(old_len, m_therange.getStart() + old_len, m_therange.getEnd() + delta));
		m_drag_start_x = e.x;
		repaint();
	}
	if (RangeChanged)
		RangeChanged(m_therange);
}

void zoom_scrollbar::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& wd)
{
    float delta =  -0.1f * wd.deltaY;

    double old_len = m_therange.getLength();
    m_therange.setStart(jlimit(0.0, 1.0 - old_len, m_therange.getStart() + delta));
    m_therange.setEnd(jlimit(old_len, m_therange.getStart() + old_len, m_therange.getEnd() + delta));

    repaint();

    if (RangeChanged)
        RangeChanged(m_therange);
}


void zoom_scrollbar::mouseEnter(const MouseEvent & event)
{
	m_hot_area = get_hot_area(event.x, event.y);
	repaint();
}

void zoom_scrollbar::mouseExit(const MouseEvent &)
{
	m_hot_area = ha_none;
	repaint();
}

void zoom_scrollbar::paint(Graphics &g)
{
    int radius = 16;
#if JUCE_IOS
    radius *= 2;
#endif

    Colour basecolor = Theme::well;
    g.setColour(basecolor);

    Colour barcolor = Theme::border;

	g.fillRect(0, 0, getWidth(), getHeight());
	int x0 = (int)(getWidth()*m_therange.getStart());
	int x1 = (int)(getWidth()*m_therange.getEnd());
    if (m_hot_area == ha_handle)
        barcolor = barcolor.brighter(0.5f); //Colours::white.withAlpha(0.8f);

    g.setColour(barcolor);

    //g.fillRect(x0, 0, x1 - x0, getHeight());
    g.fillRoundedRectangle(x0, 0, x1 - x0, getHeight(), 8.0f);

    // edge handles

    Colour handlecol = Theme::mutedText;
    if (m_hot_area == ha_left_edge)
        g.setColour(handlecol.brighter());
    else g.setColour(handlecol);

    g.fillRoundedRectangle(x0, 0, radius, getHeight(), 8.0f);

    if (m_hot_area == ha_right_edge)
        g.setColour(handlecol.brighter());
    else g.setColour(handlecol);

    g.fillRoundedRectangle(x1 - radius, 0, radius, getHeight(), 8.0f);

}

void zoom_scrollbar::setRange(Range<double> rng, bool docallback)
{
	if (rng.isEmpty())
		return;
	m_therange = rng.constrainRange({ 0.0,1.0 });
	if (RangeChanged && docallback)
		RangeChanged(m_therange);
	repaint();
}

zoom_scrollbar::hot_area zoom_scrollbar::get_hot_area(int x, int)
{
    int radius = 16;
#if JUCE_IOS
    radius *= 2;
#endif
	int x0 = (int)(getWidth()*m_therange.getStart());
	int x1 = (int)(getWidth()*m_therange.getEnd());
	if (is_in_range(x, x0 - radius, x0 + radius))
		return ha_left_edge;
	if (is_in_range(x, x1 - radius, x1 + radius))
		return ha_right_edge;
	if (is_in_range(x, x0 + radius, x1 - radius))
		return ha_handle;
	return ha_none;
}

RatioMixerEditor::RatioMixerEditor(int numratios)
{
	for (int i = 0; i < numratios; ++i)
	{
		auto ratslid = std::make_unique<Slider>(Slider::LinearHorizontal,Slider::TextBoxBelow);
		ratslid->setRange(0.125, 8.0);
		ratslid->onValueChange = [this,i]() {OnRatioChanged(i, m_ratio_sliders[i]->getValue()); };
        ratslid->setNumDecimalPlacesToDisplay(3);
        addAndMakeVisible(ratslid.get());
		m_ratio_sliders.emplace_back(std::move(ratslid));
		
		auto ratlevslid = std::make_unique<Slider>();
		ratlevslid->setRange(0.0, 1.0);
        ratlevslid->setNumDecimalPlacesToDisplay(3);
		ratlevslid->setSliderStyle(Slider::LinearVertical);
        if (i==2) {
            ratlevslid->setValue(1.0,dontSendNotification);
            ratlevslid->setDoubleClickReturnValue(true, 1.0);
        }
        else {
            ratlevslid->setValue(0.0,dontSendNotification);
            ratlevslid->setDoubleClickReturnValue(true, 0.0);
        }
		ratlevslid->onValueChange = [this, i]() { OnRatioLevelChanged(i, m_ratio_level_sliders[i]->getValue()); };
		addAndMakeVisible(ratlevslid.get());
		m_ratio_level_sliders.emplace_back(std::move(ratlevslid));

        auto ratlab = std::make_unique<Label>();
        ratlab->setJustificationType(Justification::centred);
        ratlab->setText(String(i+1), dontSendNotification);
        addAndMakeVisible(ratlab.get());
        m_labels.emplace_back(std::move(ratlab));
	}

    if (numratios > 0) m_ratio_sliders[0]->setDoubleClickReturnValue(true, 0.25);
    if (numratios > 1) m_ratio_sliders[1]->setDoubleClickReturnValue(true, 0.5);
    if (numratios > 2) m_ratio_sliders[2]->setDoubleClickReturnValue(true, 1.0);
    if (numratios > 3) m_ratio_sliders[3]->setDoubleClickReturnValue(true, 2.0);
    if (numratios > 4) m_ratio_sliders[4]->setDoubleClickReturnValue(true, 3.0);
    if (numratios > 5) m_ratio_sliders[5]->setDoubleClickReturnValue(true, 4.0);
    if (numratios > 6) m_ratio_sliders[6]->setDoubleClickReturnValue(true, 1.5);
    if (numratios > 7) m_ratio_sliders[7]->setDoubleClickReturnValue(true, 2/3.0);

	startTimer(200);
	setOpaque(true);
}

void RatioMixerEditor::resized()
{
    int minslidw = 65;
    int maxslidw = 120;
    int minslidh = 45;
    int minrslidh = 32;
    int maxrslidh = 45;
    FlexBox contentbox;
    contentbox.flexDirection = FlexBox::Direction::row;
    contentbox.flexWrap = FlexBox::Wrap::wrap;
    //contentbox.alignContent = FlexBox::AlignContent::flexStart;

    std::vector<FlexBox> itemboxes;
    itemboxes.resize(m_ratio_sliders.size());

	int nsliders = (int) m_ratio_sliders.size();
	int slidw = getWidth() / nsliders;

    for (int i = 0; i < nsliders; ++i)
	{
        itemboxes[i].flexDirection = FlexBox::Direction::column;
        itemboxes[i].items.add(FlexItem(minslidw, minslidh, *m_ratio_level_sliders[i]).withFlex(1));
        itemboxes[i].items.add(FlexItem(minslidw, minrslidh, *m_ratio_sliders[i]).withFlex(1).withMaxHeight(maxrslidh));

        contentbox.items.add(FlexItem(minslidw, minslidh + minrslidh, itemboxes[i]).withMargin(1).withFlex(1).withMaxWidth(maxslidw));
	}

    contentbox.performLayout(getLocalBounds().reduced(1));

    for (int i = 0; i < nsliders; ++i)
    {
        m_labels[i]->setBounds(m_ratio_level_sliders[i]->getX(), m_ratio_level_sliders[i]->getY() + 1, m_ratio_level_sliders[i]->getWidth() - 2 , 16);
        m_ratio_level_sliders[i]->setMouseDragSensitivity(jmax(128, m_ratio_level_sliders[i]->getHeight()));
        m_ratio_sliders[i]->setMouseDragSensitivity(jmax(128, m_ratio_sliders[i]->getWidth()));
    }
}

void RatioMixerEditor::timerCallback()
{
	if (!GetParameterValue)
		return;
	for (int i = 0; i < m_ratio_level_sliders.size(); ++i)
	{
		double v = GetParameterValue(0, i);
		if (v!=m_ratio_sliders[i]->getValue())
			m_ratio_sliders[i]->setValue(v, dontSendNotification);
		v = GetParameterValue(1, i);
		if (v!=m_ratio_level_sliders[i]->getValue())
			m_ratio_level_sliders[i]->setValue(v, dontSendNotification);
	}
}

void RatioMixerEditor::setSlidersSnap(bool flag)
{
    for (int i = 0; i < m_ratio_level_sliders.size(); ++i) {
        m_ratio_level_sliders[i]->setSliderSnapsToMousePosition(flag);
        m_ratio_sliders[i]->setSliderSnapsToMousePosition(flag);
    }
}


void RatioMixerEditor::paint(Graphics & g)
{
	g.fillAll(Theme::panel);
    /*
    g.setColour(Theme::text);
	auto nsliders = m_ratio_sliders.size();
	int slidw = getWidth() / nsliders;
	for (int i = 0; i < 8; ++i)
		g.drawText(String(i + 1), slidw / 2 + slidw * i - 8, 1, 15, 15, Justification::centred);
     */
}

FreeFilterComponent::FreeFilterComponent(PaulstretchpluginAudioProcessor* proc) 
	: m_env(proc->getStretchSource()->getMutex()), m_cs(proc->getStretchSource()->getMutex()), m_proc(proc)
{
    m_viewport = std::make_unique<Viewport>();
    m_viewport->setViewedComponent(&m_container, false);
    addAndMakeVisible(m_viewport.get());

	addAndMakeVisible(m_env);
	const auto& pars = m_proc->getParameters();
	m_parcomps.emplace_back(std::make_unique<ParameterComponent>(pars[cpi_freefilter_shiftx],false));
	m_container.addAndMakeVisible(m_parcomps.back().get());
	m_parcomps.emplace_back(std::make_unique<ParameterComponent>(pars[cpi_freefilter_shifty], false));
    m_container.addAndMakeVisible(m_parcomps.back().get());
	m_parcomps.emplace_back(std::make_unique<ParameterComponent>(pars[cpi_freefilter_scaley], false));
    m_container.addAndMakeVisible(m_parcomps.back().get());
	m_parcomps.emplace_back(std::make_unique<ParameterComponent>(pars[cpi_freefilter_tilty], false));
    m_container.addAndMakeVisible(m_parcomps.back().get());
	m_parcomps.emplace_back(std::make_unique<ParameterComponent>(pars[cpi_freefilter_randomy_numbands], false));
    m_container.addAndMakeVisible(m_parcomps.back().get());
	m_parcomps.emplace_back(std::make_unique<ParameterComponent>(pars[cpi_freefilter_randomy_rate], false));
    m_container.addAndMakeVisible(m_parcomps.back().get());
	m_parcomps.emplace_back(std::make_unique<ParameterComponent>(pars[cpi_freefilter_randomy_amount], false));
    m_container.addAndMakeVisible(m_parcomps.back().get());
}

void FreeFilterComponent::resized()
{
    int minslidwidth = 230;
    int slidh = 24;
    int margin = 1;

#if JUCE_IOS
    slidh = 28;
#endif

    FlexBox mainbox;

    FlexBox slidbox;
    slidbox.flexDirection = FlexBox::Direction::column;

    slidbox.items.add(FlexItem(3, 2).withMargin(0));


    for (int i = 0; i < m_parcomps.size(); ++i)
    {
        //m_parcomps[i]->setBounds(1, 1+25*i, m_slidwidth - 2, 24);
        slidbox.items.add(FlexItem(minslidwidth, slidh, *m_parcomps[i]).withMargin(margin).withFlex(0));
    }

    int minh = 0;
    for (auto & item : slidbox.items ) {
        minh += item.minHeight + item.margin.top + item.margin.bottom;
    }

    int vpminh = 3*slidh + 3*margin;

    if (minslidwidth < getWidth() * 0.4) {

        mainbox.flexDirection = FlexBox::Direction::row;

        //m_env.setBounds(m_slidwidth, 0, getWidth() - m_slidwidth, getHeight());



        mainbox.items.add(FlexItem(minslidwidth, vpminh, *m_viewport).withMargin(0).withFlex(1).withMaxWidth(m_slidwidth));
        mainbox.items.add(FlexItem(100, 50, m_env).withMargin(0).withFlex(3));
    }
    else {
        mainbox.flexDirection = FlexBox::Direction::column;

        //m_env.setBounds(m_slidwidth, 0, getWidth() - m_slidwidth, getHeight());

        slidbox.flexDirection = FlexBox::Direction::column;
        slidbox.flexWrap = FlexBox::Wrap::wrap;


        mainbox.items.add(FlexItem(minslidwidth, vpminh, *m_viewport).withMargin(0).withFlex(0));
        mainbox.items.add(FlexItem(100, 3).withMargin(0));
        mainbox.items.add(FlexItem(100, 50, m_env).withMargin(0).withFlex(3));
    }

    mainbox.performLayout(getLocalBounds());

    auto contw =  m_viewport->getWidth() - (minh > m_viewport->getHeight() ? m_viewport->getScrollBarThickness() : 0);
    auto contbounds = Rectangle<int>(0, 0, contw, minh);
    m_container.setBounds(contbounds);
    slidbox.performLayout(contbounds);

    for (int i = 0; i < m_parcomps.size(); ++i)
    {
        if (auto * slid = m_parcomps[i]->getSlider()) {
            slid->setMouseDragSensitivity(jmax(128, slid->getWidth() - slid->getTextBoxWidth()));
        }
    }
}

void FreeFilterComponent::paint(Graphics & g)
{
    g.setColour(Theme::panel);

	g.fillRect(0, 0, getWidth(), getHeight());
}

void FreeFilterComponent::updateParameterComponents()
{
	for (auto& e : m_parcomps)
		e->updateComponent();
}

void FreeFilterComponent::setSlidersSnap(bool flag)
{
    for (auto& e : m_parcomps) {
        if (auto * slid = e->getSlider())
            slid->setSliderSnapsToMousePosition(flag);
    }
}


ParameterGroupComponent::ParameterGroupComponent(const String & name_, int groupid, PaulstretchpluginAudioProcessor* proc, bool showtoggle)
:name(name_), groupId(groupid), m_proc(proc), m_bgcolor(Theme::panel), m_selbgcolor(Theme::accentPanel)
{
    if (name_.isNotEmpty()) {
        m_namelabel = std::make_unique<Label>("name", name);
        m_namelabel->setInterceptsMouseClicks(false, false); // let clicks/drags reach the group
        addAndMakeVisible(m_namelabel.get());
    }

    if (showtoggle) {
        //m_enableButton = std::make_unique<DrawableButton>("ena", DrawableButton::ImageFitted);
        //m_enableButton = std::make_unique<ToggleButton>();
        //m_enableButton->setColour(DrawableButton::backgroundOnColourId, Colours::blue);
        m_enableButton = std::make_unique<DrawableButton>("reven", DrawableButton::ButtonStyle::ImageFitted);
        auto powerimg = makePowerIcon(false);
        auto powerselimg = makePowerIcon(true);
        m_enableButton->setImages(powerimg.get(), nullptr, nullptr, nullptr, powerselimg.get());
        m_enableButton->setClickingTogglesState(true);
        m_enableButton->setColour(TextButton::buttonColourId, Colours::transparentBlack);
        m_enableButton->setColour(TextButton::buttonOnColourId, Colours::transparentBlack);
        m_enableButton->setColour(DrawableButton::backgroundColourId, Colours::transparentBlack);
        m_enableButton->setColour(DrawableButton::backgroundOnColourId, Colours::transparentBlack);

        m_enableButton->onClick = [this]() {
            if (groupId < 0) {
                if (EnabledChangedCallback)
                    EnabledChangedCallback();
            }
            else {
                auto order = m_proc->getStretchSource()->getSpectrumProcessOrder();
                for (int i=0; i < order.size(); ++i) {
                    if (order[i].m_index == groupId) {
                        toggleBool(order[i].m_enabled);
                        m_enableButton->setToggleState(order[i].m_enabled->get(), dontSendNotification);
                        if (EnabledChangedCallback)
                            EnabledChangedCallback();
                        break;
                    }
                }
            }
        };
        addAndMakeVisible(m_enableButton.get());
    }

}

int ParameterGroupComponent::getMinimumHeight(int forWidth)
{
    if (m_lastForWidth != forWidth || m_lastCompSize != m_parcomps.size()) {
        m_minHeight = doLayout(Rectangle<int>(0,0, forWidth, 2000));

        m_lastForWidth = forWidth;
        m_lastCompSize = (int) m_parcomps.size();
    }

    return m_minHeight;
}

void ParameterGroupComponent::addParameterComponent(ParameterComponent * pcomp)
{
    if (pcomp) {
        addAndMakeVisible(pcomp);
        m_parcomps.push_back(pcomp);
        //m_parcomps.emplace_back(pcomp);
    }
}

void ParameterGroupComponent::replaceParameterComponent(ParameterComponent * oldcomp, ParameterComponent * newcomp)
{
    for (int i = 0; i < m_parcomps.size(); ++i)
    {
        if (m_parcomps[i] == oldcomp) {
            removeChildComponent(oldcomp);
            addAndMakeVisible(newcomp);
            m_parcomps[i] = newcomp;
            resized();
            break;
        }
    }
}


int ParameterGroupComponent::doLayout(Rectangle<int> bounds)
{
    int titlew = m_namelabel ? 100 : m_enableButton ? 40 : 0;
    int enablew = m_enableButton ? 40 : 0;
    int enablemaxh = 34;
    int minitemw = 260;
    int choiceminitemw = 110;
    int togglew = 200;
    int minitemh = 26;
    int margin = 1;
    int outsidemargin = 4;

#if JUCE_IOS
    minitemh = 34;
    outsidemargin = 4;
#endif


    FlexBox mainbox;
    mainbox.flexDirection = FlexBox::Direction::row;

    // grip area (painted in paint() when reorderable); reserved on every group so the
    // power buttons of fixed and reorderable rows line up
    mainbox.items.add(FlexItem(gripWidth, minitemh));

    FlexBox contentbox;
    contentbox.flexDirection = FlexBox::Direction::row;
    contentbox.flexWrap = FlexBox::Wrap::wrap;
    contentbox.alignContent = FlexBox::AlignContent::flexStart;

    FlexBox titlebox;

    if (titlew > 0) {
        titlebox.flexDirection = FlexBox::Direction::row;
        //titlebox.items.add(FlexItem(4, minitemh));

        if (m_enableButton) {
            titlebox.items.add(FlexItem(enablew, minitemh, *m_enableButton).withMargin(margin).withMaxHeight(enablemaxh));
        }

        if (m_namelabel) {
            titlebox.items.add(FlexItem(titlew-enablew, minitemh, *m_namelabel).withMargin(margin).withFlex(1));
        }

        auto titleitem = FlexItem(titlew, enablemaxh, titlebox).withMargin(1);
        if (m_parcomps.empty())
            titleitem = titleitem.withFlex(1); // title-only row (module edited in its own tab)
        mainbox.items.add(titleitem);
    }

    if (m_parcomps.empty()) {
        // title-only row (Ratio mixer, Free filter), optionally with its editor expanded underneath
        m_titleRowHeight = enablemaxh + 2;
        const int resetw = m_resetButton ? 60 : 0;
        mainbox.performLayout(bounds.withHeight(m_titleRowHeight).withTrimmedRight(30 + resetw)); // room for chevron + reset
        if (m_resetButton)
            m_resetButton->setBounds(bounds.getRight() - 30 - resetw, bounds.getY() + (m_titleRowHeight - 22) / 2, resetw - 6, 22);
        int h = m_titleRowHeight;
        if (m_expandContent != nullptr && m_expanded) {
            m_expandContent->setBounds(bounds.getX() + gripWidth + 6, bounds.getY() + m_titleRowHeight + 2,
                                       jmax(0, bounds.getWidth() - gripWidth - 14), m_expandHeight);
            h += m_expandHeight + 10;
        }
        return h;
    }

    // one label width for the whole row (from the row width, not each control's width),
    // so the value boxes of the first column line up from row to row
    const int rowLabelWidth = bounds.getWidth() < 420 ? 60 : bounds.getWidth() < 560 ? 100 : 134; // 134 fits "Stretch amount" in bold

    for (int i = 0; i < m_parcomps.size(); ++i)
    {
        m_parcomps[i]->setLabelWidth(rowLabelWidth);
        if (m_parcomps[i]->getComboBox()) {
            contentbox.items.add(FlexItem(choiceminitemw, minitemh, *m_parcomps[i]).withMargin(margin).withFlex(0.1));
        }
        else if (m_parcomps[i]->getDrawableButton()) {
            // icon toggle (e.g. direction): small square button
            contentbox.items.add(FlexItem(40, minitemh, *m_parcomps[i]).withMargin(margin).withFlex(0));
        }
        else if (m_parcomps[i]->getToggleButton()) {
            // checkboxes take only the room their label needs, at the end of the row
            contentbox.items.add(FlexItem(togglew, minitemh, *m_parcomps[i]).withMargin(margin).withFlex(0));
        }
        else {
            contentbox.items.add(FlexItem(minitemw, minitemh, *m_parcomps[i]).withMargin(margin).withFlex(m_parcomps[i]->getLayoutFlex()));
        }
    }

    mainbox.items.add(FlexItem(minitemw, minitemh, contentbox).withFlex(1).withMargin(outsidemargin));


    mainbox.performLayout(bounds);

    int minh = contentbox.items.size() > 0 ? contentbox.items.getLast().currentBounds.getBottom() + margin + outsidemargin : minitemh;

    return minh;
}

void ParameterGroupComponent::resized()
{

    doLayout(getLocalBounds());
}

void ParameterGroupComponent::paint(Graphics & g)
{
    // on (or no power button): the normal row background; off: no fill and a fainter border, so switched-off
    // rows recede. The power icon shows the state, so active rows don't need a coloured fill.
    const bool isOn = !m_enableButton || m_enableButton->getToggleState() || !allowDisableFade;
    const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    // off rows keep a faint version of the fill, so they still read as rows
    g.setColour(isOn ? m_bgcolor : m_bgcolor.withMultipliedAlpha(0.4f));
    g.fillRoundedRectangle(bounds, 6.0f);
    // no borders: the fill separates active rows; an outline only appears while the row is being dragged
    if (m_dragHighlighted) {
        g.setColour(Theme::accent);
        g.drawRoundedRectangle(bounds, 6.0f, 1.5f);
    }

    if (m_reorderable) {
        // grip: two columns of dots
        g.setColour(Theme::mutedText.withAlpha(0.8f));
        const float cy = (m_expandContent != nullptr ? m_titleRowHeight : getHeight()) * 0.5f; // on the title line
        const float dot = 2.6f, step = 5.0f;
        for (int row = -2; row <= 2; ++row) {
            for (int col = 0; col < 2; ++col) {
                g.fillEllipse(4.5f + col * step, cy + row * step - dot * 0.5f, dot, dot);
            }
        }
    }

    if (m_expandContent != nullptr)
    {
        // chevron at the right of the title line: > collapsed, v expanded
        const float cx = (float)getWidth() - 18.0f, cy = m_titleRowHeight * 0.5f, r = 4.5f;
        Path chevron;
        if (m_expanded) { chevron.startNewSubPath(cx - r, cy - r * 0.5f); chevron.lineTo(cx, cy + r * 0.5f); chevron.lineTo(cx + r, cy - r * 0.5f); }
        else            { chevron.startNewSubPath(cx - r * 0.5f, cy - r); chevron.lineTo(cx + r * 0.5f, cy); chevron.lineTo(cx - r * 0.5f, cy + r); }
        g.setColour(Theme::mutedText);
        g.strokePath(chevron, PathStrokeType(1.6f, PathStrokeType::mitered, PathStrokeType::rounded));
    }
}

void ParameterGroupComponent::setExpandableContent(Component* content, int height)
{
    m_expandContent = content;
    m_expandHeight = height;
    if (content != nullptr) {
        addChildComponent(content);
        content->setVisible(m_expanded);
    }
    m_lastForWidth = -1; // force min height recalculation
}

void ParameterGroupComponent::setResetAction(std::function<void()> action)
{
    if (!m_resetButton) {
        // a quiet text link: no button background, muted text that brightens on hover
        m_resetButton = std::make_unique<TextButton>("Reset");
        m_resetButton->setColour(TextButton::buttonColourId, Colours::transparentBlack);
        m_resetButton->setColour(TextButton::buttonOnColourId, Colours::transparentBlack);
        m_resetButton->setColour(TextButton::textColourOffId, Theme::mutedText.withAlpha(0.75f));
        m_resetButton->setColour(ComboBox::outlineColourId, Colours::transparentBlack);
        m_resetButton->setMouseCursor(MouseCursor::PointingHandCursor);
        m_resetButton->setTooltip("Reset this module's settings to their defaults");
        addAndMakeVisible(m_resetButton.get());
    }
    m_resetButton->onClick = std::move(action);
    m_lastForWidth = -1;
    resized();
}

void ParameterGroupComponent::setExpanded(bool expanded)
{
    if (m_expanded == expanded)
        return;
    m_expanded = expanded;
    if (m_expandContent != nullptr)
        m_expandContent->setVisible(expanded);
    m_lastForWidth = -1;
    repaint();
    if (ExpandedChanged)
        ExpandedChanged(); // the owner re-lays out the rows (this row's height changed)
}

void ParameterGroupComponent::setReorderable(bool flag)
{
    m_reorderable = flag;
    setMouseCursor(flag ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
    m_lastForWidth = -1; // force min height recalculation
    resized();
}

void ParameterGroupComponent::mouseDown(const MouseEvent& e)
{
    if (m_reorderable && ReorderDragStarted)
        ReorderDragStarted(e);
}

void ParameterGroupComponent::mouseDrag(const MouseEvent& e)
{
    if (m_reorderable && ReorderDragged && e.mouseWasDraggedSinceMouseDown())
        ReorderDragged(e);
}

void ParameterGroupComponent::mouseDoubleClick(const MouseEvent&)
{
    for (auto* pc : m_parcomps)
        pc->resetToDefault();
}

void ParameterGroupComponent::mouseUp(const MouseEvent& e)
{
    if (m_reorderable && ReorderDragEnded)
        ReorderDragEnded();
    if (Clicked && !e.mouseWasDraggedSinceMouseDown())
        Clicked();
}

void ParameterGroupComponent::updateParameterComponents()
{
    bool enabled = true;

    if (m_enableButton && groupId >= 0) {
        auto order = m_proc->getStretchSource()->getSpectrumProcessOrder();
        for (int i=0; i < order.size(); ++i) {
            if (order[i].m_index == groupId) {
                enabled = order[i].m_enabled->get();
                m_enableButton->setToggleState(enabled, dontSendNotification);
                m_enableButton->setAlpha(enabled ? 1.0f : 0.75f);
                break;
            }
        }
    }
    else if (m_enableButton) {
        enabled = m_enableButton->getToggleState();
    }

    for (auto& e : m_parcomps) {
        e->updateComponent();
        e->setAlpha((enabled || !allowDisableFade) ? 1.0f : 0.42f);
    }
    if (m_namelabel) // title-only rows (Ratio mixer, Free filter) fade too
        m_namelabel->setAlpha((enabled || !allowDisableFade) ? 1.0f : 0.5f);
    if (m_expandContent != nullptr)
        m_expandContent->setAlpha((enabled || !allowDisableFade) ? 1.0f : 0.55f);
    repaint();
}

void AudioFilePreviewComponent::processBlock(double sr, AudioBuffer<float>& buf)
{
	if (m_reader != nullptr)
	{
		m_reader->read(&buf, 0, buf.getNumSamples(), m_playpos, true, true);
		m_playpos += buf.getNumSamples();
		if (m_playpos >= m_reader->lengthInSamples)
			m_playpos = 0;
	}
}

PanelOverlay::PanelOverlay(const String& title, Component* content, std::unique_ptr<Component> ownedContent)
	: m_content(content), m_ownedContent(std::move(ownedContent))
{
	setWantsKeyboardFocus(true);
	m_heading.setText(title, dontSendNotification);
	m_heading.setFont(Font(18.0f, Font::bold));
	addAndMakeVisible(m_heading);
	m_closeButton.setButtonText("Close");
	m_closeButton.onClick = [this] { if (onDismiss) onDismiss(); };
	addAndMakeVisible(m_closeButton);
	if (m_content != nullptr)
		addAndMakeVisible(m_content);
}

PanelOverlay::~PanelOverlay()
{
	// content that isn't owned (e.g. the settings view) just gets detached
	if (m_content != nullptr && m_ownedContent == nullptr)
		removeChildComponent(m_content);
}

juce::Rectangle<int> PanelOverlay::getPanelBounds() const
{
	const int w = jmin(m_panelWidth, getWidth());
	const int x = jlimit(0, jmax(0, getWidth() - w), m_panelX);
	int h = getHeight();
	if (getContentHeight)
		h = jmin(getHeight(), 10 + 36 + 8 + getContentHeight() + 12); // header + content + padding
	return { x, 0, w, h };
}

void PanelOverlay::resized()
{
	auto content = getPanelBounds().reduced(10);
	auto header = content.removeFromTop(36);
	m_closeButton.setBounds(header.removeFromRight(64).reduced(0, 3));
	m_heading.setBounds(header);
	content.removeFromTop(8);
	if (m_content != nullptr)
		m_content->setBounds(content);
}

void PanelOverlay::paint(Graphics& g)
{
	g.fillAll(Theme::canvas.withAlpha(0.72f));
	const auto panel = getPanelBounds();
	DropShadow(Colours::black.withAlpha(0.8f), 22, { 0, 6 }).drawForRectangle(g, panel);
	g.setColour(Theme::raised);
	g.fillRoundedRectangle(panel.toFloat(), 6.0f);
}

void PanelOverlay::mouseDown(const MouseEvent& e)
{
	if (!getPanelBounds().contains(e.getPosition()) && onDismiss)
		onDismiss();
}

bool PanelOverlay::keyPressed(const KeyPress& key)
{
	if (key == KeyPress::escapeKey && onDismiss)
	{
		onDismiss();
		return true;
	}
	return false;
}

MyFileBrowserComponent::MyFileBrowserComponent(PaulstretchpluginAudioProcessor & p) :
	 m_filefilter(p.m_afm->getWildcardForAllFormats(),String(),String()), m_proc(p)
{
	setWantsKeyboardFocus(true);
	m_heading.setText("Audio browser", dontSendNotification);
	m_heading.setFont(Font(18.0f, Font::bold));
	addAndMakeVisible(m_heading);
	m_closeButton.setButtonText("Close");
	m_closeButton.onClick = [this] { if (onDismiss) onDismiss(); };
	addAndMakeVisible(m_closeButton);
	m_lastInputButton.onClick = [this] {
		const auto previous = m_lastInputFile;
		if (!loadFile(previous))
			return;
		m_fbcomp->setRoot(previous.getParentDirectory());
		if (onDismiss)
			onDismiss();
	};
	addChildComponent(m_lastInputButton);

	String initiallocfn = m_proc.m_propsfile->m_props_file->getValue("importfilefolder",
		File::getSpecialLocation(File::userHomeDirectory).getFullPathName());
	File initialloc(initiallocfn);
	m_fbcomp = std::make_unique<FileBrowserComponent>(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
		initialloc, &m_filefilter, nullptr);
	m_fbcomp->addListener(this);
	addAndMakeVisible(m_fbcomp.get());
	//setLookAndFeel(&m_filebwlookandfeel);
}

MyFileBrowserComponent::~MyFileBrowserComponent()
{
	setLookAndFeel(nullptr);
}

void MyFileBrowserComponent::resized()
{
	auto content = getPanelBounds().reduced(10);
	auto header = content.removeFromTop(36);
	m_closeButton.setBounds(header.removeFromRight(64).reduced(0, 3));
	m_heading.setBounds(header);
	content.removeFromTop(8);
	if (m_lastInputButton.isVisible())
	{
		m_lastInputButton.setBounds(content.removeFromTop(30));
		content.removeFromTop(8);
	}
	m_fbcomp->setBounds(content);
}

void MyFileBrowserComponent::updateLastInputShortcut()
{
	m_lastInputFile = m_proc.getLastInputFile();
	m_lastInputButton.setVisible(m_lastInputFile != File{});
	m_lastInputButton.setButtonText("Last input - " + m_lastInputFile.getFileName());
	m_lastInputButton.setTooltip(m_lastInputFile.getFullPathName());
	resized();
}

void MyFileBrowserComponent::paint(Graphics & g)
{
	// same look as the Output and Settings panels
	g.fillAll(Theme::canvas.withAlpha(0.72f));
	const auto panel = getPanelBounds();
	DropShadow(Colours::black.withAlpha(0.8f), 22, { 0, 6 }).drawForRectangle(g, panel);
	g.setColour(Theme::raised);
	g.fillRoundedRectangle(panel.toFloat(), 6.0f);
}

juce::Rectangle<int> MyFileBrowserComponent::getPanelBounds() const
{
	const int w = jmin(getWidth(), jlimit(270, 580, roundToInt(getWidth() * 0.55f)));
	return getLocalBounds().withWidth(w).withX(jlimit(0, jmax(0, getWidth() - w), m_panelX));
}

void MyFileBrowserComponent::mouseDown(const MouseEvent& event)
{
	if (!getPanelBounds().contains(event.getPosition()) && onDismiss)
		onDismiss();
}

void MyFileBrowserComponent::selectionChanged()
{
}

void MyFileBrowserComponent::fileClicked(const File & file, const MouseEvent & e)
{
}

void MyFileBrowserComponent::fileDoubleClicked(const File & file)
{
	loadFile(file);
}

bool MyFileBrowserComponent::loadFile(const File& file)
{
	const bool loaded = m_proc.setAudioFile(URL(file)).isEmpty();
	if (loaded)
		m_proc.m_propsfile->m_props_file->setValue("importfilefolder", file.getParentDirectory().getFullPathName());
	updateLastInputShortcut();
	return loaded;
}

void MyFileBrowserComponent::browserRootChanged(const File & newRoot)
{
	m_proc.m_propsfile->m_props_file->setValue("importfilefolder", newRoot.getFullPathName());
}
