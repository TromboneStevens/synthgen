#include "PluginEditor.h"
#include "Parameters.h"

ChaosSynthEditor::ChaosSynthEditor (ChaosSynthProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    using namespace chaos::params;

    // Knob grid, in display order.
    addKnob (osc1Wave,     "Osc1 Wave");
    addKnob (osc1Level,    "Osc1 Lvl");
    addKnob (osc1Semi,     "Osc1 Semi");
    addKnob (osc2Wave,     "Osc2 Wave");
    addKnob (osc2Level,    "Osc2 Lvl");
    addKnob (osc2Semi,     "Osc2 Semi");
    addKnob (osc2Detune,   "Osc2 Detune");
    addKnob (filterType,   "Flt Type");
    addKnob (filterCutoff, "Cutoff");
    addKnob (filterRes,    "Reso");
    addKnob (filterEnvAmt, "Flt Env");
    addKnob (ampAttack,    "Amp A");
    addKnob (ampDecay,     "Amp D");
    addKnob (ampSustain,   "Amp S");
    addKnob (ampRelease,   "Amp R");
    addKnob (fenvAttack,   "FEnv A");
    addKnob (fenvDecay,    "FEnv D");
    addKnob (fenvSustain,  "FEnv S");
    addKnob (fenvRelease,  "FEnv R");
    addKnob (lfoRate,      "LFO Rate");
    addKnob (lfoToCutoff,  "LFO>Cut");
    addKnob (lfoToPitch,   "LFO>Pit");
    addKnob (noiseLevel,   "Noise");
    addKnob (pitchEnvAmt,  "Pitch Env");
    addKnob (pitchEnvDecay,"Pitch Drop");
    addKnob (driveAmt,     "Drive");
    addKnob (reverbMix,    "Reverb");
    addKnob (masterGain,   "Master");

    // Randomize button.
    randomizeButton.onClick = [this] { processor.randomizeNow(); };
    randomizeButton.setColour (juce::TextButton::buttonColourId,
                               juce::Colour (0xff8e2de2));
    addAndMakeVisible (randomizeButton);

    // Chaos slider.
    chaosSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    chaosSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
    chaosAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, ::chaos::params::chaos, chaosSlider);
    addAndMakeVisible (chaosSlider);

    chaosLabel.setJustificationType (juce::Justification::centredLeft);
    chaosLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible (chaosLabel);

    // FX bypass toggles.
    fxLabel.setJustificationType (juce::Justification::centredLeft);
    fxLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    fxLabel.setFont (juce::FontOptions (13.0f).withStyle ("Bold"));
    addAndMakeVisible (fxLabel);

    addFxToggle (driveOn,  "Drive");
    addFxToggle (reverbOn, "Reverb");

    // Category dice buttons.
    categoryLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    categoryLabel.setFont (juce::FontOptions (13.0f).withStyle ("Bold"));
    categoryLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (categoryLabel);

    addCategoryButton (Randomizer::Category::Bass,   "Bass");
    addCategoryButton (Randomizer::Category::Lead,   "Lead");
    addCategoryButton (Randomizer::Category::Pluck,  "Pluck");
    addCategoryButton (Randomizer::Category::Drum,   "Drum");
    addCategoryButton (Randomizer::Category::Random, "Random");
    refreshCategoryHighlight();

    setSize (720, 540);
}

ChaosSynthEditor::~ChaosSynthEditor() = default;

void ChaosSynthEditor::addKnob (const juce::String& paramID, const juce::String& text)
{
    auto* k = new Knob();
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 16);
    addAndMakeVisible (k->slider);

    k->label.setText (text, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setColour (juce::Label::textColourId, juce::Colours::white);
    k->label.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (k->label);

    k->attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, paramID, k->slider);

    knobs.add (k);
}

void ChaosSynthEditor::addFxToggle (const juce::String& paramID, const juce::String& text)
{
    auto* t = new FxToggle();
    t->button.setButtonText (text);
    t->button.setColour (juce::ToggleButton::textColourId, juce::Colours::white);
    addAndMakeVisible (t->button);
    t->attach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, paramID, t->button);
    fxToggles.add (t);
}

void ChaosSynthEditor::addCategoryButton (Randomizer::Category category,
                                          const juce::String& text)
{
    auto* c = new CatButton();
    c->category = category;
    c->button.setButtonText (text);
    c->button.onClick = [this, category]
    {
        processor.randomizeAs (category);  // select + roll in one click
        refreshCategoryHighlight();
    };
    addAndMakeVisible (c->button);
    categoryButtons.add (c);
}

void ChaosSynthEditor::refreshCategoryHighlight()
{
    const auto active = processor.getCategory();
    for (auto* c : categoryButtons)
    {
        const bool on = (c->category == active);
        c->button.setColour (juce::TextButton::buttonColourId,
                             on ? juce::Colour (0xff8e2de2)
                                : juce::Colour (0xff3a2a55));
    }
}

void ChaosSynthEditor::paint (juce::Graphics& g)
{
    juce::ColourGradient grad (juce::Colour (0xff1b1030), 0, 0,
                               juce::Colour (0xff0a0a14), 0, (float) getHeight(), false);
    g.setGradientFill (grad);
    g.fillAll();

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (22.0f).withStyle ("Bold"));
    g.drawText ("ChaosSynth", 16, 10, 300, 28, juce::Justification::centredLeft);
}

void ChaosSynthEditor::resized()
{
    auto area = getLocalBounds();

    // Top strip: title (left) + randomize + chaos (right).
    auto top = area.removeFromTop (48);
    top.removeFromLeft (170); // leave room for the painted title
    randomizeButton.setBounds (top.removeFromLeft (150).reduced (6));
    chaosLabel.setBounds (top.removeFromLeft (60));
    chaosSlider.setBounds (top.reduced (6));

    // Category dice row.
    auto catStrip = area.removeFromTop (34);
    catStrip.removeFromLeft (16);
    categoryLabel.setBounds (catStrip.removeFromLeft (52));
    for (auto* c : categoryButtons)
        c->button.setBounds (catStrip.removeFromLeft (100).reduced (3));

    // FX bypass strip.
    auto fxStrip = area.removeFromTop (34);
    fxStrip.removeFromLeft (16);
    fxLabel.setBounds (fxStrip.removeFromLeft (40));
    for (auto* t : fxToggles)
        t->button.setBounds (fxStrip.removeFromLeft (110).reduced (2));

    // Knob grid.
    const int cols = 6;
    const int cellW = area.getWidth() / cols;
    const int cellH = 96;
    for (int i = 0; i < knobs.size(); ++i)
    {
        const int col = i % cols;
        const int row = i / cols;
        juce::Rectangle<int> cell (area.getX() + col * cellW,
                                   area.getY() + row * cellH,
                                   cellW, cellH);
        auto labelArea = cell.removeFromBottom (16);
        knobs[i]->slider.setBounds (cell.reduced (6));
        knobs[i]->label.setBounds (labelArea);
    }
}
