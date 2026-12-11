#include "PluginEditor.h"
#include "Parameters.h"

ChaosSynthEditor::ChaosSynthEditor (ChaosSynthProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    using namespace chaos::params;

    // Knob grid. The last arg marks the high-value knobs shown on the clean
    // MAIN tab; everything appears on the ADVANCED tab.
    const bool M = true; // "main tab" for readability below
    addKnob (osc1Wave,     "Osc1 Wave");
    addKnob (osc1Level,    "Osc1 Lvl");
    addKnob (osc1Semi,     "Osc1 Semi");
    addKnob (osc2Wave,     "Osc2 Wave");
    addKnob (osc2Level,    "Osc2 Lvl");
    addKnob (osc2Semi,     "Osc2 Semi");
    addKnob (osc2Detune,   "Osc2 Detune");
    addKnob (filterType,   "Flt Type",  M);
    addKnob (filterCutoff, "Cutoff",    M);
    addKnob (filterRes,    "Reso",      M);
    addKnob (filterEnvAmt, "Flt Env",   M);
    addKnob (ampAttack,    "Amp A",     M);
    addKnob (ampDecay,     "Amp D",     M);
    addKnob (ampSustain,   "Amp S");
    addKnob (ampRelease,   "Amp R",     M);
    addKnob (fenvAttack,   "FEnv A");
    addKnob (fenvDecay,    "FEnv D");
    addKnob (fenvSustain,  "FEnv S");
    addKnob (fenvRelease,  "FEnv R");
    addKnob (lfoRate,      "LFO Rate");
    addKnob (lfoToCutoff,  "LFO>Cut");
    addKnob (lfoToPitch,   "LFO>Pit");
    addKnob (lfo2Rate,     "LFO2 Rate");
    addKnob (lfo2ToCutoff, "LFO2>Cut");
    addKnob (lfo2ToPitch,  "LFO2>Pit");
    addKnob (unisonVoices, "Unison",    M);
    addKnob (unisonDetune, "Detune",    M);
    addKnob (unisonWidth,  "Width");
    addKnob (fmAmount,     "FM",        M);
    addKnob (glideTime,    "Glide");
    addKnob (noiseLevel,   "Noise");
    addKnob (noiseType,    "Noise Typ");
    addKnob (pitchEnvAmt,  "Pitch Env");
    addKnob (pitchEnvDecay,"Pitch Drop");
    addKnob (driveAmt,     "Drive",     M);
    addKnob (chorusMix,    "Chorus",    M);
    addKnob (phaserMix,    "Phaser",    M);
    addKnob (delayMix,     "Delay",     M);
    addKnob (delayTime,    "Dly Time",  M);
    addKnob (delayFeedback,"Dly FB");
    addKnob (reverbMix,    "Reverb",    M);
    addKnob (masterGain,   "Master",    M);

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

    addFxToggle (normalize, "Norm");
    addFxToggle (monoMode, "Mono");
    addFxToggle (driveOn,  "Drive");
    addFxToggle (chorusOn, "Chorus");
    addFxToggle (phaserOn, "Phaser");
    addFxToggle (delayOn,  "Delay");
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

    // Genre selector (biases every roll). Not an APVTS param -- lives in the
    // randomizer -- so wire it directly.
    genreLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    genreLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (genreLabel);
    for (int g = 0; g < chaos::genre::NumGenres; ++g)
        genreBox.addItem (chaos::genre::name (g), g + 1); // itemId 1-based
    genreBox.setSelectedId (processor.getGenre() + 1, juce::dontSendNotification);
    genreBox.onChange = [this] { processor.setGenre (genreBox.getSelectedId() - 1); };
    addAndMakeVisible (genreBox);

    // Kit mode toggle.
    kitButton.setClickingTogglesState (true);
    kitButton.onClick = [this]
    {
        processor.setKitMode (kitButton.getToggleState());
        refreshKitUI();
    };
    kitButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffe0632d));
    addAndMakeVisible (kitButton);

    // MPC pads.
    padsLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    padsLabel.setFont (juce::FontOptions (13.0f).withStyle ("Bold"));
    padsLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (padsLabel);

    addPad (chaos::kit::Kick,      "KICK");
    addPad (chaos::kit::Snare,     "SNARE");
    addPad (chaos::kit::ClosedHat, "C.HAT");
    addPad (chaos::kit::OpenHat,   "O.HAT");
    addPad (chaos::kit::Clap,      "CLAP");
    addPad (chaos::kit::Candy,     "CANDY");
    refreshKitUI();

    // Mod matrix section.
    modLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    modLabel.setFont (juce::FontOptions (13.0f).withStyle ("Bold"));
    addAndMakeVisible (modLabel);
    for (int i = 1; i <= chaos::params::kNumModSlots; ++i)
        addModRow (i);

    // LFO tempo-sync controls.
    syncLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    syncLabel.setFont (juce::FontOptions (13.0f).withStyle ("Bold"));
    addAndMakeVisible (syncLabel);
    setupSyncCtl (lfo1Sync,    "LFO1", chaos::params::lfoSync,  chaos::params::lfoDivision);
    setupSyncCtl (lfo2SyncCtl, "LFO2", chaos::params::lfo2Sync, chaos::params::lfo2Division);

    // Tab buttons: Main (clean) vs Advanced (everything).
    mainTabButton.setClickingTogglesState (true);
    advTabButton.setClickingTogglesState (true);
    mainTabButton.onClick = [this] { setTab (false); };
    advTabButton.onClick  = [this] { setTab (true); };
    mainTabButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff8e2de2));
    advTabButton.setColour  (juce::TextButton::buttonOnColourId, juce::Colour (0xff8e2de2));
    addAndMakeVisible (mainTabButton);
    addAndMakeVisible (advTabButton);

    setTab (false);       // start on the clean Main tab (also sets size)
}

ChaosSynthEditor::~ChaosSynthEditor() = default;

void ChaosSynthEditor::addKnob (const juce::String& paramID, const juce::String& text, bool isMain)
{
    auto* k = new Knob();
    k->isMain = isMain;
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

void ChaosSynthEditor::addPad (int piece, const juce::String& text)
{
    auto* pad = new Pad();
    pad->piece = piece;
    pad->button.setButtonText (text);
    pad->button.onClick = [this, piece] { processor.triggerPiece (piece); };
    pad->button.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2a2a3a));
    addAndMakeVisible (pad->button);

    // Lock toggle: keeps this piece's sound through a reroll.
    pad->lock.setButtonText ("Lock");
    pad->lock.setClickingTogglesState (true);
    pad->lock.setToggleState (processor.isPieceLocked (piece), juce::dontSendNotification);
    pad->lock.onClick = [this, piece, pad]
    {
        processor.setPieceLocked (piece, pad->lock.getToggleState());
        refreshKitUI();
    };
    pad->lock.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffe0632d));
    addAndMakeVisible (pad->lock);

    pads.add (pad);
}

void ChaosSynthEditor::setTab (bool advanced)
{
    showAdvanced = advanced;
    mainTabButton.setToggleState (! advanced, juce::dontSendNotification);
    advTabButton.setToggleState (advanced, juce::dontSendNotification);
    applyTabVisibility();
    // Advanced needs more height for the mod matrix + sync strip; Main is clean.
    setSize (860, advanced ? 860 : 620);
    resized();
}

void ChaosSynthEditor::applyTabVisibility()
{
    // Knobs: Main tab shows only the curated 'main' knobs; Advanced shows all.
    for (auto* k : knobs)
    {
        const bool vis = showAdvanced || k->isMain;
        k->slider.setVisible (vis);
        k->label.setVisible (vis);
    }
    // Mod matrix + LFO sync are advanced-only.
    modLabel.setVisible (showAdvanced);
    for (auto* r : modRows)
    {
        r->src.setVisible (showAdvanced);
        r->dst.setVisible (showAdvanced);
        r->depth.setVisible (showAdvanced);
    }
    syncLabel.setVisible (showAdvanced);
    for (auto* c : { &lfo1Sync, &lfo2SyncCtl })
    {
        c->sync.setVisible (showAdvanced);
        c->division.setVisible (showAdvanced);
        c->name.setVisible (showAdvanced);
    }
}

void ChaosSynthEditor::refreshKitUI()
{
    const bool kit = processor.isKitMode();
    kitButton.setToggleState (kit, juce::dontSendNotification);
    // Pads only make sense (and only sound right) in kit mode.
    for (auto* p : pads)
    {
        p->button.setEnabled (kit);
        p->button.setAlpha (kit ? 1.0f : 0.4f);
        p->lock.setEnabled (kit);
        p->lock.setAlpha (kit ? 1.0f : 0.4f);
    }
    // In kit mode the category dice is bypassed (RANDOMIZE rolls a kit), so dim it.
    for (auto* c : categoryButtons)
        c->button.setAlpha (kit ? 0.4f : 1.0f);
}

void ChaosSynthEditor::setupSyncCtl (SyncCtl& c, const juce::String& label,
                                     const char* syncId, const char* divId)
{
    c.name.setText (label, juce::dontSendNotification);
    c.name.setColour (juce::Label::textColourId, juce::Colours::white);
    c.name.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (c.name);

    c.sync.setButtonText ("Sync");
    c.sync.setColour (juce::ToggleButton::textColourId, juce::Colours::white);
    addAndMakeVisible (c.sync);

    c.division.addItemList ({ "1/1", "1/2", "1/4", "1/8", "1/16", "1/4T", "1/8D" }, 1);
    addAndMakeVisible (c.division);

    c.syncAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, syncId, c.sync);
    c.divAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, divId, c.division);
}

void ChaosSynthEditor::addModRow (int slot)
{
    auto* row = new ModRow();

    row->src.addItemList ({ "LFO1", "LFO2", "AmpEnv", "FiltEnv", "Velocity" }, 1);
    row->dst.addItemList ({ "Off", "Cutoff", "Pitch", "Osc2 Lvl", "FM", "Pan", "Volume" }, 1);
    addAndMakeVisible (row->src);
    addAndMakeVisible (row->dst);

    row->depth.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    row->depth.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 14);
    addAndMakeVisible (row->depth);

    row->srcAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, juce::String::formatted (chaos::params::modSrcFmt, slot), row->src);
    row->dstAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, juce::String::formatted (chaos::params::modDstFmt, slot), row->dst);
    row->depthAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, juce::String::formatted (chaos::params::modDepthFmt, slot), row->depth);

    modRows.add (row);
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

    // Top strip: title (left) + tabs + randomize + chaos.
    auto top = area.removeFromTop (48);
    top.removeFromLeft (150); // leave room for the painted title
    mainTabButton.setBounds (top.removeFromLeft (64).reduced (4, 10));
    advTabButton.setBounds  (top.removeFromLeft (84).reduced (4, 10));
    randomizeButton.setBounds (top.removeFromLeft (120).reduced (6));
    kitButton.setBounds (top.removeFromLeft (92).reduced (6));
    genreBox.setBounds (top.removeFromLeft (100).reduced (4));
    chaosLabel.setBounds (top.removeFromLeft (48));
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
        t->button.setBounds (fxStrip.removeFromLeft (108).reduced (2));

    // Advanced-only bottom sections: LFO sync strip + mod matrix.
    if (showAdvanced)
    {
        auto syncArea = area.removeFromBottom (34);
        syncArea.removeFromLeft (16);
        syncLabel.setBounds (syncArea.removeFromLeft (80));
        auto layoutSync = [&] (SyncCtl& c)
        {
            c.name.setBounds     (syncArea.removeFromLeft (48).reduced (2));
            c.sync.setBounds     (syncArea.removeFromLeft (64).reduced (2));
            c.division.setBounds (syncArea.removeFromLeft (70).reduced (2));
            syncArea.removeFromLeft (10);
        };
        layoutSync (lfo1Sync);
        layoutSync (lfo2SyncCtl);

        auto modArea = area.removeFromBottom (140);
        modLabel.setBounds (modArea.removeFromTop (20).withTrimmedLeft (16));
        for (auto* row : modRows)
        {
            auto r = modArea.removeFromTop (28).reduced (16, 2);
            row->src.setBounds   (r.removeFromLeft (110).reduced (2));
            row->dst.setBounds   (r.removeFromLeft (110).reduced (2));
            row->depth.setBounds (r.removeFromLeft (70).reduced (2));
        }
    }

    // Right-side MPC pad column: each row is [big pad][Lock].
    auto padCol = area.removeFromRight (190);
    padsLabel.setBounds (padCol.removeFromTop (22));
    const int padH = juce::jlimit (48, 80, padCol.getHeight() / (int) pads.size());
    for (auto* p : pads)
    {
        auto row = padCol.removeFromTop (padH).reduced (6, 4);
        p->lock.setBounds (row.removeFromRight (46).reduced (2));
        p->button.setBounds (row.reduced (2));
    }

    // Knob grid: lay out only the VISIBLE knobs so the Main tab packs tightly
    // (its ~16 curated knobs) and the Advanced tab shows all of them.
    const int cols = 6;
    const int cellW = area.getWidth() / cols;
    const int cellH = 96;
    int idx = 0;
    for (auto* k : knobs)
    {
        if (! k->slider.isVisible())
            continue;
        const int col = idx % cols;
        const int row = idx / cols;
        juce::Rectangle<int> cell (area.getX() + col * cellW,
                                   area.getY() + row * cellH,
                                   cellW, cellH);
        auto labelArea = cell.removeFromBottom (16);
        k->slider.setBounds (cell.reduced (6));
        k->label.setBounds (labelArea);
        ++idx;
    }
}
