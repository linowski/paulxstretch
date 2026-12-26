// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2020 Jesse Chappell

#pragma once


#include "JuceHeader.h"

namespace PaulXStretchColours
{
    inline const Colour canvas { 0xff12161c };
    inline const Colour panel { 0xff1b232d };
    inline const Colour raised { 0xff252f3b };
    inline const Colour well { 0xff101820 };
    inline const Colour border { 0xff384656 };
    inline const Colour text { 0xffe8eff6 };
    inline const Colour mutedText { 0xffa9b8c8 };
    inline const Colour accent { 0xff80ded1 };
    inline const Colour accentTrack { 0xff4a9b95 };
    inline const Colour accentPanel { 0xff233e41 };
    inline const Colour recording { 0xffff877f };
    inline const Colour recordingPanel { 0xff482c33 };
    inline const Colour fftWindow { 0xffe9c27d };   // soft amber, FFT window overlay
    inline const Colour freeze { 0xff9fc8ff };      // ice blue, frozen state
    inline const Colour smear { fftWindow };        // smear shares the FFT amber: it's part of the same window display
}

class CustomLookAndFeel   : public LookAndFeel_V4
{
public:
    CustomLookAndFeel();

    void setLanguageCode(const String & lang);

    //void fillWithBackgroundTexture (Graphics&);
    //static void fillWithBackgroundTexture (Component&, Graphics&);

    void setLabelCornerRadius(float val) { labelCornerRadius = val; }
    float getLabelCornerRadius() const { return labelCornerRadius; }
    
    void drawTabButton (TabBarButton& button, Graphics&, bool isMouseOver, bool isMouseDown) override;
    void drawTabbedButtonBarBackground (TabbedButtonBar&, Graphics&) override;
    void drawTabAreaBehindFrontButton (TabbedButtonBar&, Graphics&, int, int) override;
    void drawTabButtonText (TabBarButton& button, Graphics& g, bool isMouseOver, bool isMouseDown) override;
    int getTabButtonSpaceAroundImage() override;

    int getTabButtonBestWidth (TabBarButton&, int tabDepth) override;
    int getTabButtonOverlap (int tabDepth) override { return 0; } // the default (-1) makes the bar rescale the tabs
    static juce::Rectangle<float> getTabShapeBounds (const TabBarButton&); // where a tab is drawn, inside its button
    juce::Rectangle<int> getTabButtonExtraComponentBounds (const TabBarButton&, juce::Rectangle<int>& textArea, Component& extraComp) override;

    void createTabTextLayout (const TabBarButton& button, float length, float depth,
                              Colour colour, TextLayout& textLayout);

    //Typeface::Ptr getTypefaceForFont (const Font& font) override;

    Font getMenuBarFont (MenuBarComponent& menuBar, int /*itemIndex*/, const String& /*itemText*/) override;

    
    Button* createSliderButton (Slider&, const bool isIncrement) override;
    Label* createSliderTextBox (Slider&) override;
    
    Font getTextButtonFont (TextButton&, int buttonHeight) override;
    void drawButtonText (Graphics& g, TextButton& button, bool /*isMouseOverButton*/, bool /*isButtonDown*/) override;

    void drawButtonTextWithAlignment (Graphics& g, TextButton& button, bool /*isMouseOverButton*/, bool /*isButtonDown*/, Justification textjust = Justification::centred) ;

    void drawBubble (Graphics&, BubbleComponent&, const Point<float>& tip, const juce::Rectangle<float>& body) override;


    void drawFileBrowserRow (Graphics&, int width, int height,
                             const File& file, const String& filename, Image* icon,
                             const String& fileSizeDescription, const String& fileTimeDescription,
                             bool isDirectory, bool isItemSelected, int itemIndex,
                             DirectoryContentsDisplayComponent&) override;
    
    Button* createFileBrowserGoUpButton() override;

    void layoutFileBrowserComponent (FileBrowserComponent&,
                                     DirectoryContentsDisplayComponent*,
                                     FilePreviewComponent*,
                                     ComboBox* currentPathBox,
                                     TextEditor* filenameBox,
                                     Button* goUpButton) override;


    void drawTreeviewPlusMinusBox (Graphics& g, const juce::Rectangle<float>& area,
                                   Colour backgroundColour, bool isOpen, bool isMouseOver) override;


    void drawToggleButton (Graphics& g, ToggleButton& button,
                           bool isMouseOverButton, bool isButtonDown) override;


    void drawTickBox (Graphics&, Component&,
                      float x, float y, float w, float h,
                      bool ticked, bool isEnabled, bool isMouseOverButton, bool isButtonDown) override;

    void drawRotarySlider (Graphics& g, int x, int y, int width, int height, float sliderPos,
                           const float rotaryStartAngle, const float rotaryEndAngle, Slider& slider) override;

    void drawLinearSlider (Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           const Slider::SliderStyle, Slider&) override;
    
    Font getSliderPopupFont (Slider&) override;
    int getSliderPopupPlacement (Slider&) override;

    int getSliderThumbRadius (Slider& slider) override;

    Slider::SliderLayout getSliderLayout (Slider& slider) override;

    void drawDrawableButton (Graphics& g, DrawableButton& button,
                             bool /*isMouseOverButton*/, bool /*isButtonDown*/) override;

    
    void drawCallOutBoxBackground (CallOutBox& box, Graphics& g,
                                   const Path& path, Image& cachedImage) override;

    Font getLabelFont (Label& label) override;
    void drawLabel (Graphics& g, Label& label) override;
    
    PopupMenu::Options getOptionsForComboBoxPopupMenu (ComboBox&, Label&) override;

    Justification sliderTextJustification = Justification::centred;

    
protected:
    
    Font myFont;
    float fontScale;
    
    float labelCornerRadius = 4.0f;
    String languageCode;

public:


};

// Tabs at the top whose front tab and page share one continuous outline.
class FramedTabs : public TabbedComponent
{
public:
    explicit FramedTabs (Colour surroundings); // the colour around it, shown outside the rounded bottom corners
    void paintOverChildren (Graphics&) override;
    const Colour outside;
};

class CustomBigTextLookAndFeel   : public CustomLookAndFeel
{
public:
    CustomBigTextLookAndFeel(float maxTextSize=32.0f);
    
    Font getTextButtonFont (TextButton&, int buttonHeight) override;
    Button* createSliderButton (Slider&, const bool isIncrement) override;
    Label* createSliderTextBox (Slider&) override;

    void drawToggleButton (Graphics& g, ToggleButton& button,
                           bool isMouseOverButton, bool isButtonDown) override;

    Justification textJustification = Justification::centred;
    
protected:
    float maxSize;
    
};

