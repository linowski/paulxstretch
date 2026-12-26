// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2017 Xenakios
// Copyright (C) 2020 Jesse Chappell



#include "PluginProcessor.h"
//extern std::unique_ptr<PropertiesFile> g_propsfile;
#include "RenderSettingsComponent.h"
#include "CustomLookAndFeel.h"

RenderSettingsComponent::RenderSettingsComponent (PaulstretchpluginAudioProcessor* mc)
{
    m_proc = mc;
	addAndMakeVisible(&m_labelMaxOutDuration);
	m_labelMaxOutDuration.setText("Max duration (h:mm:ss)", dontSendNotification);
    m_labelMaxOutDuration.setJustificationType(Justification::centredLeft);
	addAndMakeVisible(&m_editorMaxOutDuration);
	m_editorMaxOutDuration.setText("1:00:00", dontSendNotification);
	m_editorMaxOutDuration.setTooltip("Longest file to export, as h:mm:ss or mm:ss (a plain number is hours)");
	addAndMakeVisible(&m_toggleFloatClip);
	m_toggleFloatClip.setButtonText("Clip");
	m_toggleFloatClip.setToggleState(false, dontSendNotification);
	addAndMakeVisible(&m_normalizeToggle);
	m_normalizeToggle.setButtonText("Normalize to -1 dBFS");
	m_normalizeToggle.setTooltip("After exporting, scale the whole file so its loudest peak is at -1 dBFS");
	m_normalizeToggle.setToggleState(mc->m_propsfile->m_props_file->getBoolValue(ID_lastrendernormalize, false), dontSendNotification);
	addAndMakeVisible(&labelSamplerate);
	labelSamplerate.setText("Sample rate", dontSendNotification);
    labelSamplerate.setJustificationType(Justification::centredLeft);
	addAndMakeVisible(&comboBoxSamplerate);
    comboBoxSamplerate.addItem("Source sample rate", 1);
	comboBoxSamplerate.addItem("44100", 44100);
	comboBoxSamplerate.addItem("48000", 48000);
	comboBoxSamplerate.addItem("88200", 88200);
	comboBoxSamplerate.addItem("96000", 96000);

    comboBoxSamplerate.addListener (this);

	addAndMakeVisible(&labelBitDepth);
	labelBitDepth.setText("Format", dontSendNotification);
    labelBitDepth.setJustificationType(Justification::centredLeft);
	addAndMakeVisible(&comboBoxBitDepth);
    comboBoxBitDepth.addItem (TRANS("16 bit PCM"), 1);
    comboBoxBitDepth.addItem (TRANS("24 bit PCM"), 2);
    comboBoxBitDepth.addItem (TRANS("32 bit floating point"), 3);
    comboBoxBitDepth.addListener (this);

	addAndMakeVisible(&buttonRender);
    buttonRender.setButtonText (TRANS("Export"));
    buttonRender.addListener (this);
    // the one primary action in the panel: a warm red that belongs with the app's recording coral
    buttonRender.setColour (TextButton::buttonColourId, Colour (0xffd2483f));
    buttonRender.setColour (TextButton::buttonOnColourId, Colour (0xffe35a50));
    buttonRender.setColour (TextButton::textColourOffId, Colours::white);
    buttonRender.setColour (TextButton::textColourOnId, Colours::white);
    buttonRender.setMouseCursor (MouseCursor::PointingHandCursor);
    buttonRender.addShortcut (KeyPress (KeyPress::returnKey)); // Enter renders

	addAndMakeVisible(&label3);
	label3.setText("Loops (approx.)", dontSendNotification);
    label3.setJustificationType(Justification::centredLeft);
	addAndMakeVisible(&numLoopsEditor);
    numLoopsEditor.setMultiLine (false);
    numLoopsEditor.setReturnKeyStartsNewLine (false);
    numLoopsEditor.setReadOnly (false);
    numLoopsEditor.setCaretVisible (true);
    numLoopsEditor.setText (TRANS("1"));

	addAndMakeVisible(&label4);
	label4.setText("Output file", dontSendNotification);
	label4.setVisible(false); // the FILE heading names the field; the field gets the full width
    label4.setJustificationType(Justification::centredLeft);

#if JUCE_IOS
    if (JUCEApplication::isStandaloneApp()) {
        addAndMakeVisible(&m_shareAfterRenderToggle);
        m_shareAfterRenderToggle.setButtonText("Share after export");
        bool lastshare = m_proc->m_propsfile->m_props_file->getBoolValue(ID_lastrendershare, false);
        m_shareAfterRenderToggle.setToggleState(lastshare, dontSendNotification);
    }
#endif

	addAndMakeVisible(&outfileNameEditor);
    outfileNameEditor.setMultiLine (false);
    outfileNameEditor.setReturnKeyStartsNewLine (false);
    outfileNameEditor.setReadOnly (false);
    outfileNameEditor.setScrollbarsShown (true);
    outfileNameEditor.setCaretVisible (true);
	outfileNameEditor.addListener(this);

	addAndMakeVisible(&buttonSelectFile);
	buttonSelectFile.setTooltip("Choose the file to export to");
	buttonSelectFile.setButtonText (TRANS("..."));
    buttonSelectFile.addListener (this);
	setSize (prefWidth, prefHeight);
	comboBoxSamplerate.setSelectedId(1);
    comboBoxBitDepth.setSelectedId(3);
	m_suggestedOutputFile = suggestOutputFile(*m_proc);
	m_plainOutputFile = suggestOutputFile(*m_proc, false);
#if JUCE_IOS
	outfileNameEditor.setText(m_suggestedOutputFile.getFileName(), dontSendNotification);
#else
	outfileNameEditor.setText(m_suggestedOutputFile.getFullPathName(), dontSendNotification);
#endif

	for (auto [heading, text] : { std::pair<Label*, const char*>{ &m_sectionFile, "OUTPUT FILE" },
	                              std::pair<Label*, const char*>{ &m_sectionFormat, "FORMAT" },
	                              std::pair<Label*, const char*>{ &m_sectionLength, "LENGTH" },
	                              std::pair<Label*, const char*>{ &m_sectionSource, "SOURCE" } })
	{
		heading->setText(text, dontSendNotification);
		heading->setFont(Font(11.5f, Font::bold));
		heading->setColour(Label::textColourId, PaulXStretchColours::mutedText.withAlpha(0.75f));
		heading->setJustificationType(Justification::bottomLeft);
		addAndMakeVisible(heading);
	}

	for (auto [label, text] : { std::pair<Label*, const char*>{ &m_labelSource, "Source length" },
	                            std::pair<Label*, const char*>{ &m_labelResult, "Output length" } })
	{
		label->setText(text, dontSendNotification);
		label->setJustificationType(Justification::centredLeft);
		addAndMakeVisible(label);
	}
	for (auto* value : { &m_valueSource, &m_valueResult })
	{
		value->setJustificationType(Justification::centredLeft);
		addAndMakeVisible(value);
	}

	// text fields are vertically centred in resized(), to sit like the dropdowns next to them
	m_editorMaxOutDuration.setTextToShowWhenEmpty("h:mm:ss", PaulXStretchColours::mutedText);
	m_labelMaxOutDuration.setTooltip(m_editorMaxOutDuration.getTooltip());

    numLoopsEditor.setVisible(m_proc->getStretchSource()->isLoopingEnabled());
	label3.setVisible(m_proc->getStretchSource()->isLoopingEnabled());

	// what to export: several regions are most likely all wanted, else the selection, else the whole file
	m_regions = m_proc->getAllRegions();
	const int numRegions = (int)m_regions.size();
	const bool hasActive = numRegions > (int)m_proc->getRegions().size();
	if (numRegions > 1)
		m_comboWhat.addItem("Regions, one file each", AllRegions);
	else if (numRegions == 1 && !hasActive)
		m_comboWhat.addItem("Region 1", AllRegions);
	if (hasActive)
		m_comboWhat.addItem("Active selection", ActiveSelection);
	m_comboWhat.addItem("Whole file", WholeFile);
	m_comboWhat.setSelectedId(numRegions > 1 ? AllRegions : hasActive ? ActiveSelection : WholeFile, dontSendNotification);
	m_comboWhat.setTooltip("Regions are numbered as on the waveform");
	m_comboWhat.addListener(this);
	addAndMakeVisible(&m_comboWhat);
	m_labelWhat.setText("Export", dontSendNotification);
	m_labelWhat.setJustificationType(Justification::centredLeft);
	addAndMakeVisible(&m_labelWhat);

	m_fileHint.setFont(Font(13.0f));
	m_fileHint.setColour(Label::textColourId, PaulXStretchColours::mutedText);
	m_fileHint.setJustificationType(Justification::centredLeft);
	m_fileHint.setMinimumHorizontalScale(1.0f);
	addAndMakeVisible(&m_fileHint);

	for (int i = 0; i < numRegions; ++i)
	{
		auto* toggle = m_fileToggles.add(new ToggleButton());
		toggle->setToggleState(true, dontSendNotification);
		toggle->onClick = [this]() { updateSummary(); };
		m_fileList.addAndMakeVisible(toggle);
	}
	m_fileListView.setViewedComponent(&m_fileList, false);
	m_fileListView.setScrollBarsShown(true, false);
	addChildComponent(&m_fileListView);
	m_fileListView.setVisible(isRegionMode());
	resized();

	updateSummary();
	startTimerHz(5); // the top bar stays usable while this panel is open, so keep the summary current
}

std::vector<Range<double>> RenderSettingsComponent::getRangesToExport() const
{
	if (isRegionMode())
	{
		std::vector<Range<double>> checked;
		for (size_t i = 0; i < m_regions.size(); ++i)
			if (m_fileToggles[(int)i]->getToggleState())
				checked.push_back(m_regions[i]);
		return checked;
	}
	if (m_comboWhat.getSelectedId() == ActiveSelection)
		return { m_proc->getTimeSelection() };
	return { Range<double>(0.0, 1.0) };
}

File RenderSettingsComponent::getOutputFile() const
{
	File outfile;
#if JUCE_IOS
	// force outfile to be in Documents
	outfile = File::getSpecialLocation(File::SpecialLocationType::userDocumentsDirectory).getChildFile(outfileNameEditor.getText());
#else
	if (File::isAbsolutePath(outfileNameEditor.getText()))
		outfile = File(outfileNameEditor.getText());
#endif
	if (outfile == File())
		return outfile;
	if (!outfile.getFileExtension().equalsIgnoreCase(".wav"))
		outfile = outfile.withFileExtension(".wav");
	// "name (2)_1.wav" would be silly: the suggested name was only made unique for a single file
	if (isRegionMode() && outfile == m_suggestedOutputFile)
		outfile = m_plainOutputFile;
	return outfile;
}

void RenderSettingsComponent::updateFileHint()
{
	// looks at the disk, so only when something changed, and every 2 seconds
	const int count = (int)m_regions.size();
	const String key = outfileNameEditor.getText() + "|" + String(m_comboWhat.getSelectedId());
	if (key == m_fileHintKey && ++m_fileHintAge < 10)
		return;
	m_fileHintKey = key;
	m_fileHintAge = 0;

	const auto outfile = getOutputFile();
	String hint;
	if (outfile == File())
		hint = "Enter a full path, or choose one with ...";
	else if (!outfile.getParentDirectory().isDirectory())
		hint = "This folder doesn't exist";
	else if (isRegionMode())
		hint = "Uncheck the files you don't need";
	else
	{
		const auto unique = outfile.getNonexistentSibling();
		hint = "Saves " + unique.getFileName();
		if (unique != outfile)
			hint << "  (" << outfile.getFileName() << " exists)";
	}
	m_fileHint.setText(hint, dontSendNotification);
	m_fileNames.clear();
	if (isRegionMode())
		for (int i = 0; i < count; ++i)
			m_fileNames.add(outfile == File() ? "Region " + String(i + 1)
				: PaulstretchpluginAudioProcessor::getRegionOutputFile(outfile, i + 1, count).getNonexistentSibling().getFileName());
}

double RenderSettingsComponent::getMaxRenderSeconds() const
{
	// h:mm:ss, mm:ss, or a plain number of hours (the old format)
	double seconds = 0.0;
	StringArray parts;
	parts.addTokens(m_editorMaxOutDuration.getText().trim(), ":", "");
	if (parts.size() == 1)
		seconds = parts[0].getDoubleValue() * 3600.0;
	else
		for (auto& part : parts)
			seconds = seconds * 60.0 + part.trim().getDoubleValue();
	return jlimit(1.0, 1000000.0, seconds);
}

int RenderSettingsComponent::getNumLoops() const
{
	int numLoops = 0;
	if (numLoopsEditor.isVisible())
		numLoops = (int) numLoopsEditor.getText().getLargeIntValue();
	return jlimit<int>(0, 1000000, numLoops);
}

void RenderSettingsComponent::updateSummary()
{
	updateFileHint();
	auto* source = m_proc->getStretchSource();
	const double sourceLength = source->getInfileLengthSeconds();
	if (sourceLength <= 0.0)
	{
		m_valueSource.setText("No input loaded", dontSendNotification);
		m_valueResult.setText("-", dontSendNotification);
		buttonRender.setButtonText(TRANS("Export"));
		return;
	}

	// same calculation as offlineRender(): range, times the loops while looping, limited by the max duration
	const int fftSize = m_proc->getFFTSizeForParameter(m_proc->getFloatParameter(cpi_fftsize)->get());
	const int loops = m_proc->getBoolParameter(cpi_looping_enabled)->get() ? jmax(1, getNumLoops()) : 1;
	const double maxLength = getMaxRenderSeconds();
	const auto ranges = getRangesToExport();
	double sourceTotal = 0.0, outputTotal = 0.0;
	bool limited = false;
	if (isRegionMode()) // each file's own length, next to its name
		for (size_t i = 0; i < m_regions.size(); ++i)
		{
			double start = m_regions[i].getStart(), end = m_regions[i].getEnd();
			sanitizeTimeRange(start, end);
			const double length = jmin(maxLength, loops * source->getOutputDurationSecondsForRange({ start, end }, fftSize));
			m_fileToggles[(int)i]->setButtonText(m_fileNames[(int)i] + "   " + secondsToString2(length, false));
		}
	for (auto& r : ranges)
	{
		double start = r.getStart(), end = r.getEnd();
		sanitizeTimeRange(start, end);
		const double length = loops * source->getOutputDurationSecondsForRange({ start, end }, fftSize);
		sourceTotal += (end - start) * sourceLength;
		outputTotal += jmin(length, maxLength);
		limited = limited || length > maxLength;
	}

	const int files = (int)ranges.size();
	const int what = m_comboWhat.getSelectedId();
	String sourceText = secondsToString2(sourceTotal, false);
	if (what != WholeFile)
		sourceText << " of " << secondsToString2(sourceLength, false);
	m_valueSource.setText(sourceText, dontSendNotification);

	String result = secondsToString2(outputTotal, false);
	if (files > 1)
		result << " in " << files << " files";
	if (loops > 1)
		result << "  (" << loops << " loops)";
	if (limited)
		result << "  (limited by max duration)";
	m_valueResult.setText(result, dontSendNotification);

	m_sectionFile.setText(isRegionMode() && m_regions.size() > 1 ? "OUTPUT FILES" : "OUTPUT FILE", dontSendNotification);
	buttonRender.setEnabled(files > 0); // nothing is checked
	buttonRender.setButtonText(files == 0 ? TRANS("Nothing selected") : files > 1 ? "Export " + String(files) + " files"
		: what == AllRegions ? TRANS("Export region")
		: what == ActiveSelection ? TRANS("Export selection") : TRANS("Export whole file"));
}

File RenderSettingsComponent::suggestOutputFile(PaulstretchpluginAudioProcessor& processor, bool unique)
{
	const auto source = processor.getAudioFile();
	const auto sourceFile = source.isLocalFile() ? source.getLocalFile() : File{};
	const auto sourceStem = sourceFile.getFileNameWithoutExtension();
	const auto renderStem = (sourceStem.isNotEmpty() ? sourceStem : String("Capture")) + "_stretched";
	auto outputFolder = File::getSpecialLocation(File::userDocumentsDirectory);

#if !JUCE_IOS
	const auto sourceFolder = sourceFile != File{} ? sourceFile.getParentDirectory() : File{};
	if (sourceFolder.isDirectory() && sourceFolder.hasWriteAccess())
		outputFolder = sourceFolder;
	else
	{
		const auto lastPath = processor.m_propsfile->m_props_file->getValue(ID_lastrenderpath);
		if (File::isAbsolutePath(lastPath))
		{
			const auto lastFolder = File(lastPath).getParentDirectory();
			if (lastFolder.isDirectory() && lastFolder.hasWriteAccess())
				outputFolder = lastFolder;
		}
	}
#endif
	return unique ? outputFolder.getNonexistentChildFile(renderStem, ".wav") : outputFolder.getChildFile(renderStem + ".wav");
}

RenderSettingsComponent::~RenderSettingsComponent()
{
	//g_propsfile->setValue("last_export_file",outfileNameEditor.getText());
}

//==============================================================================
void RenderSettingsComponent::paint (Graphics& g)
{
    if (! m_transparentBackground)
        g.fillAll(PaulXStretchColours::panel);
}

void RenderSettingsComponent::resized()
{
	// two-column form: left-aligned labels in one column, every input starting at the same x
	int labelw = 170;
	int itemh = 28;
	int rowgap = 6;
	int combow = 190;
	int shortw = 90;
	int margin = 2;
#if JUCE_IOS
	itemh = 36;
#endif

	FlexBox mainbox;
	mainbox.flexDirection = FlexBox::Direction::column;

	std::vector<FlexBox> rows;
	rows.reserve(14); // FlexItems keep pointers to these boxes, so the vector must not reallocate

	auto addRow = [&] (Component* label, std::initializer_list<FlexItem> inputs)
	{
		FlexBox& row = rows.emplace_back();
		row.flexDirection = FlexBox::Direction::row;
		row.alignItems = FlexBox::AlignItems::center;
		if (label != nullptr) row.items.add(FlexItem(labelw, itemh, *label).withMargin(margin));
		else row.items.add(FlexItem(labelw, itemh).withMargin(margin));
		for (auto& it : inputs) row.items.add(it);
		mainbox.items.add(FlexItem(0, itemh + 2 * margin, row).withMargin({ 0, 0, (float)rowgap, 0 }));
	};

	// section heading: small muted caps with a bit of space above (none above the first)
	auto addHeading = [&] (Label& heading, bool first)
	{
		mainbox.items.add(FlexItem(0, 18, heading).withMargin({ first ? 0.0f : 8.0f, 0, 4.0f, (float)margin })); // text lines up with the labels
	};

	// what to export comes first: the rest of the panel follows from it
	addHeading(m_sectionSource, true);
	addRow(&m_labelWhat, { FlexItem(250, itemh, m_comboWhat).withMargin(margin) });
	addRow(&m_labelSource, { FlexItem(combow, itemh, m_valueSource).withMargin(margin).withFlex(1) });

	addHeading(m_sectionFile, false);
	// file row: the FILE heading names it, so the field uses the full width (no label column)
	{
		FlexBox& row = rows.emplace_back();
		row.flexDirection = FlexBox::Direction::row;
		row.alignItems = FlexBox::AlignItems::center;
		row.items.add(FlexItem(150, itemh, outfileNameEditor).withMargin(margin).withFlex(1));
#if !JUCE_IOS
		row.items.add(FlexItem(36, itemh, buttonSelectFile).withMargin(margin));
#endif
		mainbox.items.add(FlexItem(0, itemh + 2 * margin, row));
		mainbox.items.add(FlexItem(0, 20, m_fileHint).withMargin({ 0, 0, (float)rowgap, (float)margin }));
	}
	if (isRegionMode())
	{
		const int lines = jmin(maxFileLines, m_fileToggles.size()); // scrolls beyond that
		mainbox.items.add(FlexItem(0, lines * fileLineHeight, m_fileListView).withMargin({ 0, 0, (float)rowgap, (float)margin }));
	}

	addHeading(m_sectionFormat, false);
	addRow(&labelSamplerate, { FlexItem(combow, itemh, comboBoxSamplerate).withMargin(margin) });
	addRow(&labelBitDepth, { FlexItem(combow, itemh, comboBoxBitDepth).withMargin(margin),
	                         FlexItem(80, itemh, m_toggleFloatClip).withMargin({ (float)margin, (float)margin, (float)margin, 10.0f }) });
	addRow(nullptr, { FlexItem(220, itemh, m_normalizeToggle).withMargin(margin) });

	addHeading(m_sectionLength, false);
	if (m_proc->getStretchSource()->isLoopingEnabled())
		addRow(&label3, { FlexItem(shortw, itemh, numLoopsEditor).withMargin(margin) });
	addRow(&m_labelMaxOutDuration, { FlexItem(shortw, itemh, m_editorMaxOutDuration).withMargin(margin) });

	// the result, right above the button
	addRow(&m_labelResult, { FlexItem(combow, itemh, m_valueResult).withMargin(margin).withFlex(1) });

	mainbox.items.add(FlexItem(0, 4).withFlex(1)); // pushes the Render row to the bottom

	FlexBox& buttonbox = rows.emplace_back();
	buttonbox.flexDirection = FlexBox::Direction::row;
#if JUCE_IOS
	if (JUCEApplication::isStandaloneApp()) {
		buttonbox.items.add(FlexItem(labelw, itemh, m_shareAfterRenderToggle).withMargin(margin).withFlex(1));
		buttonbox.items.add(FlexItem(4, itemh).withFlex(0.1).withMaxWidth(20));
	}
#endif
	buttonbox.items.insert(0, FlexItem(190, itemh + 6, buttonRender).withMargin(margin)); // left-aligned
	buttonbox.items.add(FlexItem(2, itemh).withFlex(1));
	mainbox.items.add(FlexItem(0, itemh + 6 + 2 * margin, buttonbox));

	mainbox.performLayout(getLocalBounds().reduced(2));

	if (isRegionMode())
	{
		const bool scrolls = m_fileToggles.size() > maxFileLines;
		const int w = m_fileListView.getWidth() - (scrolls ? m_fileListView.getScrollBarThickness() : 0);
		m_fileList.setSize(jmax(1, w), m_fileToggles.size() * fileLineHeight);
		for (int i = 0; i < m_fileToggles.size(); ++i)
			m_fileToggles[i]->setBounds(0, i * fileLineHeight, m_fileList.getWidth(), fileLineHeight);
	}

	// JUCE 6 text editors only justify horizontally: centre the text vertically with the top indent
	for (auto* ed : { &outfileNameEditor, &numLoopsEditor, &m_editorMaxOutDuration })
		ed->setIndents(6, jmax(0, roundToInt((ed->getHeight() - ed->getFont().getHeight()) * 0.5f) - 1));

    prefHeight = 4;

    for (auto & item : mainbox.items) {
        prefHeight += item.minHeight + item.margin.top + item.margin.bottom;
    }
}

void RenderSettingsComponent::comboBoxChanged (ComboBox* comboBoxThatHasChanged)
{
	if (comboBoxThatHasChanged == &comboBoxBitDepth)
	{
		if (comboBoxBitDepth.getSelectedId() == 3)
			m_toggleFloatClip.setEnabled(true);
		else m_toggleFloatClip.setEnabled(false);
	}
	if (comboBoxThatHasChanged == &m_comboWhat)
	{
		m_fileListView.setVisible(isRegionMode());
		updateSummary();
		resized(); // the file list changes the height, and the panel follows it
		if (auto* panel = getParentComponent())
		{
			panel->resized();
			panel->repaint();
		}
	}

}

void RenderSettingsComponent::buttonClicked (Button* buttonThatWasClicked)
{
    if (buttonThatWasClicked == &buttonRender)
    {
        const File outfile = getOutputFile();

        if (!pendingRender && outfile.getParentDirectory().exists()==false) {
			buttonClicked(&buttonSelectFile);
            pendingRender = true;
            return;
        }
        else if (outfile.getParentDirectory().exists()==false) {
            pendingRender = false;
            return;
        }

		const int numLoops = getNumLoops();
		int sampleRate = comboBoxSamplerate.getSelectedId();
		if (sampleRate == 1)
			sampleRate = 0;
		const double maxrenderlen = getMaxRenderSeconds();
		int oformat = comboBoxBitDepth.getSelectedId() - 1;
		if (oformat == 2 && m_toggleFloatClip.getToggleState())
			oformat = 3;

        std::function<void(bool,File file)> completion;

#if JUCE_IOS
        if (JUCEApplication::isStandaloneApp() && m_shareAfterRenderToggle.getToggleState()) {
            completion = [](bool status,File file) {
                // this completion handler will be called from another thread
                MessageManager::callAsync([status,file]() {

                    if (status) {
                        DBG("Finished render, sharing");
                        Array<URL> files;
                        files.add(URL(file));

                        ContentSharer::getInstance()->shareFiles(files, [](bool status, const String & message) {
                            if (status) {
                                DBG("Finished share");
                            } else {
                                DBG("Error sharing: " << message);
                            }
                        });
                    } else {
                        DBG("error rendering");
                    }
                });
            };
        }
#endif

		OfflineRenderParams renderpars{ outfile,(double)comboBoxSamplerate.getSelectedId(),
			oformat,maxrenderlen,numLoops, nullptr, completion };
		renderpars.normalize = m_normalizeToggle.getToggleState();
		m_proc->m_propsfile->m_props_file->setValue(ID_lastrendernormalize, renderpars.normalize);
		m_proc->m_propsfile->m_props_file->setValue(ID_lastrenderpath, outfile.getFullPathName());
        m_proc->m_propsfile->m_props_file->setValue(ID_lastrendershare, m_shareAfterRenderToggle.getToggleState());
		if (isRegionMode())
		{
			// checked regions only; each keeps its number from the waveform
			std::vector<PaulstretchpluginAudioProcessor::RegionFile> files;
			for (int i = 0; i < (int)m_regions.size(); ++i)
				if (m_fileToggles[i]->getToggleState())
					files.push_back({ m_regions[(size_t)i],
						PaulstretchpluginAudioProcessor::getRegionOutputFile(outfile, i + 1, (int)m_regions.size()) });
			if (files.empty())
				return;
			m_proc->renderRegions(renderpars, std::move(files));
		}
		else
		{
			if (m_comboWhat.getSelectedId() == WholeFile)
				renderpars.range = Range<double>(0.0, 1.0);
			m_proc->offlineRender(renderpars);
		}
		if (onRenderStarted)
		{
			onRenderStarted(); // the owner closes the panel (asynchronously)
			return;
		}
		if (auto pardlg = dynamic_cast<CallOutBox*>(getParentComponent()); pardlg!=nullptr)
		{
            pardlg->dismiss();
            //pardlg->exitModalState(1);
		}
		return;
    }
    else if (buttonThatWasClicked == &buttonSelectFile)
    {
        const auto typedPath = outfileNameEditor.getText();
        const auto initialFile = File::isAbsolutePath(typedPath) ? File(typedPath) : m_suggestedOutputFile;
        Component * parent = nullptr;
#if JUCE_IOS
        parent = JUCEApplication::isStandaloneApp() ? nullptr : m_proc->getActiveEditor();
#endif
        
        m_filechooser = std::make_unique<FileChooser>("Choose the file to export to...",
                                                      initialFile,
                                                      "*.wav", true, false, parent);
        m_filechooser->launchAsync(FileBrowserComponent::saveMode, [this](const FileChooser &chooser) {
            String newpath = chooser.getResult().getFullPathName();
#if JUCE_IOS
            newpath = chooser.getResult().getFileName();
#endif
            if (newpath.isNotEmpty()) {
                outfileNameEditor.setText(newpath, dontSendNotification);
            }
            if (newpath.isNotEmpty() && pendingRender) {
                buttonClicked(&buttonRender);
            }
        });
    }
}

int RenderSettingsComponent::getPreferredHeight() const
{
    return prefHeight;

#if JUCE_IOS
    if (m_proc->getStretchSource()->isLoopingEnabled())
        return 300;
    return 260;
#else
    if (m_proc->getStretchSource()->isLoopingEnabled())
        return 230;
    return 190;
#endif
}

int RenderSettingsComponent::getPreferredWidth() const
{
    return prefWidth;
}


void RenderSettingsComponent::textEditorTextChanged(TextEditor & ed)
{
	return;
}

