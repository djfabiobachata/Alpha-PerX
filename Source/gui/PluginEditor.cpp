#include "PluginEditor.h"
#include "../MidiExport.h"

using namespace juce;
using namespace PerX;

namespace Layout
{
    const Rectangle<int> top    { 10, 8, 1160, 84 };
    const Rectangle<int> gen    { 12, 102, 320, 356 };
    const Rectangle<int> seq    { 342, 102, 826, 356 };
    const Rectangle<int> guira  { 12, 468, 440, 222 };
    const Rectangle<int> bongo  { 462, 468, 706, 222 };
    const Rectangle<int> footer { 12, 700, 1156, 62 };
    const Rectangle<int> cells  { 532, 140, 626, 308 };

    // Wide view: full-width sequencer, generator moved under it, no sound panels
    const Rectangle<int> wideSeq   { 12, 102, 1156, 404 };
    const Rectangle<int> wideCells { 204, 140, 954, 356 };
    const Rectangle<int> wideGen   { 12, 514, 1156, 176 };
    const int knobH = 88, knobY = 546;

    void knobRow (std::initializer_list<Component*> knobs, int x, int width, int y)
    {
        const float w = (float) width / (float) knobs.size();
        int i = 0;
        for (auto* k : knobs)
        {
            k->setBounds (x + roundToInt (w * (float) i), y, roundToInt (w), knobH);
            ++i;
        }
    }
}

//==============================================================================
MainPanel::MainPanel (AlphaPerXProcessor& p)
    : proc (p), state (p.apvts),
      tempo (state, ParamIDs::tempo, "BPM"),
      hostSync (state, ParamIDs::hostSync, "HOST SYNC"),
      midiOut (state, ParamIDs::midiOut, "MIDI OUT"),
      room (state, ParamIDs::room, "ROOM"), output (state, ParamIDs::output, "OUTPUT", true),
      style (state, ParamIDs::style, styleNames()),
      bars (state, ParamIDs::bars, barChoices()),
      fills (state, ParamIDs::fills, fillChoices()),
      variation (state, ParamIDs::variation, "VARIATION"), density (state, ParamIDs::density, "DENSITY"),
      swing (state, ParamIDs::swing, "SWING"), humanize (state, ParamIDs::humanize, "HUMANIZE"),
      barStrip (p), cells (p),
      guiraModel (state, ParamIDs::guiraModel), bongoModel (state, ParamIDs::bongoModel),
      guiraTune (state, ParamIDs::guiraTune, "TUNE", true), guiraDecay (state, ParamIDs::guiraDecay, "LENGTH"),
      guiraTone (state, ParamIDs::guiraTone, "TONE", true), guiraLevel (state, ParamIDs::level (Guira), "LEVEL"),
      guiraPan (state, ParamIDs::pan (Guira), "PAN", true),
      bongoTune (state, ParamIDs::bongoTune, "TUNE", true), bongoDecay (state, ParamIDs::bongoDecay, "DECAY"),
      bongoTone (state, ParamIDs::bongoTone, "TONE", true),
      machoLevel (state, ParamIDs::level (Macho), "MACHO"), machoPan (state, ParamIDs::pan (Macho), "M. PAN", true),
      hembraLevel (state, ParamIDs::level (Hembra), "HEMBRA"), hembraPan (state, ParamIDs::pan (Hembra), "H. PAN", true)
{
    setOpaque (true);

    for (Component* c : std::initializer_list<Component*> {
             &playButton, &tempo, &hostSync, &midiOut, &patternLcd, &room, &output, &meter,
             &style, &bars, &fills, &variation, &density, &swing, &humanize, &generateButton,
             &wideButton, &view4, &view8, &barStrip, &cells,
             &guiraModel, &bongoModel,
             &guiraTune, &guiraDecay, &guiraTone, &guiraLevel, &guiraPan,
             &bongoTune, &bongoDecay, &bongoTone, &machoLevel, &machoPan, &hembraLevel, &hembraPan,
             &dragAll, &dragStems, &exportButton, &kitButton, &factoryButton, &info })
        addAndMakeVisible (c);

    for (int l = 0; l < numLanes; ++l)
    {
        auto* h = laneHeaders.add (new LaneHeader (proc, l));
        h->onStatus = [this] (const String& s) { setStatus (s); };
        addAndMakeVisible (h);
    }

    playButton.ledStyle = false;
    playButton.fontSize = 17.0f;
    playButton.setClickingTogglesState (true);
    playButton.setTooltip ("Play the pattern with the internal clock (standalone, or to audition while your DAW is stopped)");
    playButton.onClick = [this] { proc.previewPlaying.store (playButton.getToggleState()); };

    tempo.setTooltip ("Tempo for the standalone app and for PLAY. In a DAW the host tempo is used (shown in violet).");
    hostSync.setTooltip ("Play the pattern automatically, in sync, whenever the DAW plays. Turn off if you play Alpha PerX from dragged MIDI.");
    midiOut.setTooltip ("Send the pattern as MIDI notes to the host (to drive other instruments)");

    style.fontSize = 14.0f;
    style.setTooltip ("Bachata section: Derecho (verse), Majao (chorus), Mambo (solo / bridge)");
    bars.setTooltip ("Pattern length in bars (4/4). Up to 32 bars.");
    fills.setTooltip ("Play a fill (roll) at the end of every N bars");

    generateButton.ledStyle = false;
    generateButton.setToggleState (true, dontSendNotification);   // always lit: main call to action
    generateButton.fontSize = 19.0f;
    generateButton.setTooltip ("Generate a new pattern (locked lanes are kept)");
    generateButton.onClick = [this]
    {
        proc.generateNew();
        setStatus ("New pattern #" + String (proc.getPatternNumber()).paddedLeft ('0', 4) + " generated.");
    };

    for (auto* b : { &wideButton, &view4, &view8 })
    {
        b->ledStyle = false;
        b->fontSize = 11.5f;
    }
    wideButton.setTooltip ("Wide sequencer: see 4 or 8 bars at once (the sound panels are hidden, the generator moves below)");
    wideButton.onClick = [this] { setWide (! proc.uiWide); };
    view4.setTooltip ("Show 4 bars");
    view8.setTooltip ("Show 8 bars");
    view4.onClick = [this] { setWideBars (4); };
    view8.onClick = [this] { setWideBars (8); };

    guiraModel.setTooltip ("Guira sound model (click the arrows or the name)");
    bongoModel.setTooltip ("Bongo sound model, shared by macho and hembra");

    dragAll.createFile = [this] { return proc.writeMidi (allLanes, dragFolder()); };
    dragAll.onStatus = [this] (const String& s) { setStatus (s); };
    dragAll.setTooltip ("Drag the whole pattern (all lanes) into your DAW as one MIDI clip");

    dragStems.createFiles = [this]
    {
        Array<File> files;
        for (int l = 0; l < numLanes; ++l) files.add (proc.writeStem (1u << l, dragFolder()));
        return files;
    };
    dragStems.hint = "Hold DRAG STEMS and drag it into your DAW: one WAV per instrument.";
    dragStems.onStatus = [this] (const String& s) { setStatus (s); };
    dragStems.setTooltip ("Drag the WAV stems (guira, macho, hembra: three files) into your DAW. They loop seamlessly.");

    exportButton.ledStyle = false;
    exportButton.setTooltip ("Save MIDI files and WAV stems to a folder");
    exportButton.onClick = [this] { exportMenu(); };

    kitButton.ledStyle = false;
    kitButton.setTooltip ("Load your own sounds: choose a folder of WAV files named like guira_long_1.wav, macho_open.wav, hembra_slap.wav (see the README)");
    kitButton.onClick = [this] { chooseKit(); };
    factoryButton.ledStyle = false;
    factoryButton.setTooltip ("Back to the built-in sounds");
    factoryButton.onClick = [this] { proc.useFactoryKit(); setStatus ("Factory kit loaded."); };

    setStatus ("Alpha PerX ready. Press PLAY or start your DAW.");
    setWide (proc.uiWide);
    timerTick();
}

MainPanel::~MainPanel() = default;

void MainPanel::setWide (bool w)
{
    const int firstBar = proc.uiPage * jmax (1, proc.uiBarsPerPage);
    proc.uiWide = w;
    proc.uiBarsPerPage = w ? proc.uiWideBars : 2;
    proc.uiPage = firstBar / proc.uiBarsPerPage;

    for (Component* c : std::initializer_list<Component*> { &guiraModel, &bongoModel, &guiraTune, &guiraDecay, &guiraTone, &guiraLevel, &guiraPan,
                                                            &bongoTune, &bongoDecay, &bongoTone, &machoLevel, &machoPan, &hembraLevel, &hembraPan })
        c->setVisible (! w);
    view4.setVisible (w);
    view8.setVisible (w);
    wideButton.setToggleState (w, dontSendNotification);
    wideButton.setButtonText (w ? "NORMAL VIEW" : "WIDE VIEW");
    view4.setToggleState (proc.uiWideBars == 4, dontSendNotification);
    view8.setToggleState (proc.uiWideBars == 8, dontSendNotification);
    resized();
    repaint();
}

void MainPanel::setWideBars (int n)
{
    proc.uiWideBars = n == 8 ? 8 : 4;
    if (proc.uiWide) setWide (true);
}

void MainPanel::setStatus (const String& s)
{
    status = s;
    statusTicks = 30 * 6;
}

void MainPanel::exportMenu()
{
    PopupMenu m;
    m.addSectionHeader ("Export to a folder");
    m.addItem (1, "MIDI: all instruments in one file");
    m.addItem (2, "MIDI: one file per instrument");
    m.addItem (3, "WAV stems: one file per instrument");
    m.addItem (4, "WAV: full mix");
    m.addSeparator();
    m.addItem (5, "Everything (MIDI + WAV)");
    SafePointer<MainPanel> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&exportButton), [safe] (int what)
    {
        if (safe == nullptr || what <= 0) return;
        safe->chooser = std::make_unique<FileChooser> ("Choose the export folder", File::getSpecialLocation (File::userDocumentsDirectory));
        safe->chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
            [safe, what] (const FileChooser& fc)
            {
                const auto dir = fc.getResult();
                if (safe != nullptr && dir != File()) safe->exportTo (what, dir);
            });
    });
}

void MainPanel::exportTo (int what, const File& folder)
{
    folder.createDirectory();
    int written = 0;
    auto count = [&written] (const File& f) { if (f.existsAsFile()) ++written; };
    if (what == 1 || what == 5) count (proc.writeMidi (allLanes, folder));
    if (what == 2 || what == 5) for (int l = 0; l < numLanes; ++l) count (proc.writeMidi (1u << l, folder));
    if (what == 3 || what == 5) for (int l = 0; l < numLanes; ++l) count (proc.writeStem (1u << l, folder));
    if (what == 4 || what == 5) count (proc.writeStem (allLanes, folder));
    setStatus (String (written) + " files saved to " + folder.getFileName());
}

void MainPanel::chooseKit()
{
    const File start = proc.userKitPath.isNotEmpty() ? File (proc.userKitPath) : File::getSpecialLocation (File::userMusicDirectory);
    chooser = std::make_unique<FileChooser> ("Choose a folder with your percussion samples", start);
    SafePointer<MainPanel> safe (this);
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
        [safe] (const FileChooser& fc)
        {
            const auto dir = fc.getResult();
            if (safe == nullptr || dir == File()) return;
            String report;
            safe->proc.loadUserKitFolder (dir, report);
            safe->setStatus (report);
        });
}

//==============================================================================
void MainPanel::resized()
{
    background.invalidate();
    using namespace Layout;

    // Header
    playButton.setBounds (342, 26, 86, 44);
    tempo.setBounds (436, 26, 122, 44);
    hostSync.setBounds (568, 22, 116, 24);
    midiOut.setBounds (568, 50, 116, 24);
    patternLcd.setBounds (696, 18, 248, 58);
    room.setBounds (952, 12, 66, 78);
    output.setBounds (1020, 12, 66, 78);
    meter.setBounds (1100, 20, 34, 60);

    const bool wide = proc.uiWide;
    if (! wide)
    {
        // Generator (left column)
        style.setBounds (24, 158, 296, 32);
        bars.setBounds (24, 214, 296, 26);
        fills.setBounds (24, 266, 296, 26);
        knobRow ({ &variation, &density, &swing, &humanize }, 22, 300, 300);
        generateButton.setBounds (24, 398, 296, 46);
        wideButton.setBounds (468, 110, 104, 22);
    }
    else
    {
        // Generator (strip under the sequencer)
        style.setBounds (24, 564, 300, 32);
        fills.setBounds (24, 630, 300, 28);
        bars.setBounds (342, 564, 300, 32);
        knobRow ({ &variation, &density, &swing, &humanize }, 660, 340, 554);
        generateButton.setBounds (1010, 566, 146, 74);
        wideButton.setBounds (140, 110, 108, 22);
        view4.setBounds (256, 110, 70, 22);
        view8.setBounds (330, 110, 70, 22);
    }

    // Sequencer
    const auto cellArea = wide ? Layout::wideCells : Layout::cells;
    barStrip.setBounds (640, 110, 518, 20);
    cells.setBounds (cellArea);
    for (int l = 0; l < numLanes; ++l)
    {
        auto rb = cells.rowBounds (l).translated (cellArea.getX(), cellArea.getY());
        laneHeaders[l]->setBounds (cellArea.getX() - 178, rb.getY(), 170, rb.getHeight());
    }

    // Modules
    guiraModel.setBounds (24, 508, 416, 30);
    knobRow ({ &guiraTune, &guiraDecay, &guiraTone, &guiraLevel, &guiraPan }, 24, 416, knobY);
    bongoModel.setBounds (474, 508, 682, 30);
    knobRow ({ &bongoTune, &bongoDecay, &bongoTone, &machoLevel, &machoPan, &hembraLevel, &hembraPan }, 474, 682, knobY);

    // Footer
    dragAll.setBounds (24, 711, 168, 40);
    dragStems.setBounds (198, 711, 168, 40);
    exportButton.setBounds (372, 711, 84, 40);
    info.setBounds (464, 707, 380, 48);
    kitButton.setBounds (852, 711, 88, 40);
    factoryButton.setBounds (944, 711, 86, 40);
}

void MainPanel::renderBackground (Graphics& g)
{
    using namespace Layout;
    g.fillAll (Theme::bg);

    // Chassis
    auto chassis = getLocalBounds().toFloat().reduced (2.0f);
    g.setGradientFill (ColourGradient (Theme::chassis.brighter (0.08f), 0, 0, Theme::chassis.darker (0.4f), 0, (float) H, false));
    g.fillRoundedRectangle (chassis, 12.0f);
    g.setColour (Theme::chassisEdge);
    g.drawRoundedRectangle (chassis, 12.0f, 2.0f);

    // Top plate
    {
        auto r = top.toFloat();
        g.setGradientFill (ColourGradient (Colour (0xff2a2232), 0, r.getY(), Colour (0xff120e17), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (Colour (0x30ffffff));
        g.drawRoundedRectangle (r.reduced (1.0f), 8.0f, 1.0f);
        g.setColour (Colour (0xff000000));
        g.drawRoundedRectangle (r, 9.0f, 1.5f);
        Draw::screw (g, { r.getX() + 10.0f, r.getY() + 10.0f }, 4.0f);
        Draw::screw (g, { r.getX() + 10.0f, r.getBottom() - 10.0f }, 4.0f);
        Draw::screw (g, { r.getRight() - 10.0f, r.getY() + 10.0f }, 4.0f);
        Draw::screw (g, { r.getRight() - 10.0f, r.getBottom() - 10.0f }, 4.0f);

        // Logo
        auto logo = Rectangle<float> (28.0f, 12.0f, 300.0f, 52.0f);
        g.setFont (Theme::font (Theme::FontKind::Display, 50.0f));
        const String a = "ALPHA ", b = "PERX";
        GlyphArrangement ga;
        ga.addLineOfText (g.getCurrentFont(), a, 0, 0);
        const float aw = ga.getBoundingBox (0, -1, true).getWidth();
        g.setColour (Colour (0xff000000));
        g.drawText (a, logo.translated (2, 2), Justification::centredLeft, false);
        g.drawText (b, logo.translated (2 + aw, 2), Justification::centredLeft, false);
        g.setGradientFill (ColourGradient (Theme::orangeHot, 0, logo.getY(), Theme::orangeMid, 0, logo.getBottom(), false));
        g.drawText (a, logo, Justification::centredLeft, false);
        g.setGradientFill (ColourGradient (Colour (0xfff3ebff), 0, logo.getY(), Theme::violetBright, 0, logo.getBottom(), false));
        g.drawText (b, logo.translated (aw, 0), Justification::centredLeft, false);

        g.setFont (Theme::font (Theme::FontKind::Label, 12.5f));
        g.setColour (Theme::textDim);
        g.drawText ("LATIN PERCUSSION GENERATOR  /  BACHATA", Rectangle<float> (30.0f, 66.0f, 300.0f, 16.0f), Justification::centredLeft, false);

        g.setFont (Theme::font (Theme::FontKind::Label, 10.5f));
        g.setColour (Theme::textDim.withAlpha (0.8f));
        g.drawText ("OUT L R", Rectangle<float> (1094.0f, 80.0f, 46.0f, 10.0f), Justification::centred, false);
    }

    const bool wide = proc.uiWide;
    if (wide)
    {
        Draw::panel (g, wideSeq, "Sequencer");
        Draw::panel (g, wideGen, "Generator");
    }
    else
    {
        Draw::panel (g, gen, "Generator");
        Draw::panel (g, seq, "Sequencer");
        Draw::panel (g, guira, "Guira");
        Draw::panel (g, bongo, "Bongo  (Macho / Hembra)");
    }

    // Section labels
    auto label = [&g] (const String& t, int x, int y, int w = 296)
    {
        g.setFont (Theme::font (Theme::FontKind::Label, 12.0f));
        g.setColour (Theme::text.withAlpha (0.85f));
        g.drawText (t, x, y, w, 14, Justification::centredLeft, false);
    };
    if (wide)
    {
        label ("STYLE", 26, 548);
        label ("FILL EVERY (BARS)", 26, 614);
        label ("LENGTH (BARS)", 344, 548);
        g.setFont (Theme::font (Theme::FontKind::Label, 11.5f));
        g.setColour (Theme::textDim);
        g.drawText ("Click a bar in the BARS strip to scroll through the pattern.", 344, 630, 300, 28, Justification::centredLeft, false);
    }
    else
    {
        label ("STYLE", 26, 142);
        label ("LENGTH (BARS)", 26, 198);
        label ("FILL EVERY (BARS)", 26, 250);
    }

    // Sequencer frame
    {
        auto c = (wide ? Layout::wideCells : Layout::cells).toFloat().expanded (4.0f);
        g.setColour (Colour (0xff0a0610));
        g.fillRoundedRectangle (c, 6.0f);
        g.setColour (Colour (0x40000000));
        g.drawRoundedRectangle (c, 6.0f, 1.0f);
        g.setFont (Theme::font (Theme::FontKind::Label, 11.0f));
        g.setColour (Theme::textDim);
        g.drawText ("BARS", 598, 110, 40, 20, Justification::centredLeft, false);
    }

    // MIDI legends
    if (! wide)
    {
    g.setFont (Theme::font (Theme::FontKind::Mono, 11.0f));
    g.setColour (Theme::textDim.withAlpha (0.9f));
    g.drawText ("MIDI  73 SHORT  74 LONG", 24, 654, 416, 14, Justification::centredLeft, false);
    g.drawText ("MIDI  MACHO  60 OPEN  62 MUTE  63 SLAP  66 TIP", 474, 646, 682, 14, Justification::centredLeft, false);
    g.drawText ("      HEMBRA 61 OPEN  64 MUTE  65 SLAP  67 TIP", 474, 662, 682, 14, Justification::centredLeft, false);
    }

    // Footer plate
    {
        auto r = footer.toFloat();
        g.setGradientFill (ColourGradient (Colour (0xff221b29), 0, r.getY(), Colour (0xff0f0b13), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (Colour (0xff000000));
        g.drawRoundedRectangle (r, 9.0f, 1.5f);
        // vent grille
        auto vent = Rectangle<float> (1040.0f, 712.0f, 116.0f, 22.0f);
        for (int i = 0; i < 11; ++i)
        {
            auto slot = Rectangle<float> (vent.getX() + (float) i * 10.5f, vent.getY(), 6.0f, vent.getHeight());
            g.setColour (Colour (0xff050407));
            g.fillRoundedRectangle (slot, 3.0f);
            g.setColour (Theme::orange.withAlpha (0.18f));
            g.drawRoundedRectangle (slot, 3.0f, 0.8f);
        }
        g.setFont (Theme::font (Theme::FontKind::Label, 11.0f));
        g.setColour (Theme::textDim);
        g.drawText ("alpha  v" ALPHA_VERSION_STRING, Rectangle<float> (1040.0f, 738.0f, 116.0f, 16.0f), Justification::centredRight, false);
    }
}

void MainPanel::paint (Graphics& g)
{
    if (background.needsRender (g, getLocalBounds()))
    {
        auto cg = background.beginRender();
        renderBackground (*cg);
    }
    background.draw (g, getLocalBounds());
}

//==============================================================================
void MainPanel::timerTick()
{
    cells.update();
    barStrip.update();
    for (auto* h : laneHeaders) h->update();
    meter.setLevels (proc.outPeakL.exchange (0.0f), proc.outPeakR.exchange (0.0f));

    const bool standalone = proc.wrapperType == AudioProcessor::wrapperType_Standalone;
    tempo.setOverride (! standalone && proc.hostHasTempo.load(), proc.currentBpm.load());

    const bool preview = proc.previewPlaying.load();
    if (playButton.getToggleState() != preview) playButton.setToggleState (preview, dontSendNotification);
    const String playText = preview ? "STOP" : "PLAY";
    if (playButton.getButtonText() != playText) playButton.setButtonText (playText);

    // Pattern LCD
    const auto gs = proc.currentSettings();
    patternLcd.setLines ({ "PATTERN #" + String (proc.getPatternNumber()).paddedLeft ('0', 4),
                           styleNames()[gs.style].toUpperCase() + "  " + String (gs.bars) + (gs.bars == 1 ? " BAR" : " BARS")
                               + "  FILL " + (gs.fillEvery == 0 ? String ("OFF") : String (gs.fillEvery)) });

    // Status screen
    String transport;
    const bool host = proc.hostIsPlaying.load() && state.getRawParameterValue (ParamIDs::hostSync)->load() > 0.5f;
    if (host) transport = "> SYNCED TO HOST  " + String (proc.currentBpm.load(), 1) + " BPM";
    else if (preview) transport = "> PLAYING  " + String (proc.currentBpm.load(), 1) + " BPM";
    else transport = "> STOPPED  - press PLAY or start your DAW";

    if (statusTicks > 0) --statusTicks;
    const bool userKit = proc.isUserKit();
    if (kitButton.getToggleState() != userKit) kitButton.setToggleState (userKit, dontSendNotification);
    info.setLines ({ statusTicks > 0 ? status : "KIT: " + proc.getKitName().toUpperCase() + "   Drag MIDI or WAV into your DAW.", transport });
}

//==============================================================================
AlphaPerXEditor::AlphaPerXEditor (AlphaPerXProcessor& p)
    : AudioProcessorEditor (p), proc (p), panel (p)
{
    setLookAndFeel (&lnf);
    setOpaque (true);
    addAndMakeVisible (panel);

    const float s = jlimit (0.6f, 1.6f, proc.uiScale);
    setResizable (true, true);
    setResizeLimits (roundToInt (MainPanel::W * 0.6), roundToInt (MainPanel::H * 0.6),
                     roundToInt (MainPanel::W * 1.6), roundToInt (MainPanel::H * 1.6));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) MainPanel::W / (double) MainPanel::H);
    setSize (roundToInt (MainPanel::W * s), roundToInt (MainPanel::H * s));

    startTimerHz (30);
}

AlphaPerXEditor::~AlphaPerXEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void AlphaPerXEditor::paint (Graphics& g) { g.fillAll (Theme::bg); }

void AlphaPerXEditor::resized()
{
    const float s = (float) getWidth() / (float) MainPanel::W;
    panel.setBounds (0, 0, MainPanel::W, MainPanel::H);
    panel.setTransform (AffineTransform::scale (s));
    proc.uiScale = s;
}

void AlphaPerXEditor::timerCallback() { panel.timerTick(); }
