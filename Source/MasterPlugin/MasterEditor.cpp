#include "MasterEditor.h"
#include "Analysis/AudioFileUtils.h"

namespace am
{

namespace
{
    std::array<float, kNumBands> displayNormalise (const std::array<float, kNumBands>& bands)
    {
        float m = 0.0f;
        for (int b = 10; b <= 24; ++b) m += bands[(size_t) b];
        m /= 15.0f;
        auto out = bands;
        for (auto& v : out) v -= m;
        return out;
    }

    juce::String fmt (float v, int decimals = 1)
    {
        if (v <= -69.0f) return "---";
        return juce::String (v, decimals);
    }
}

//==============================================================================
/** Small waveform of the reference: click to listen from that point. */
class ReferenceStrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ReferenceStrip (MasterProcessor& p) : proc (p)
    {
        setTooltip ("Clicca per ascoltare il reference da quel punto (attiva ASCOLTA REF). "
                    "Il reference suona mentre la DAW e' in riproduzione.");
    }

    void refreshPeaks() { peaks = proc.getReferencePeaks(); image = {}; repaint(); }

    /** Repaints only when the playhead moved by a pixel or the state changed. */
    void tick()
    {
        const double len = proc.getRefLengthSec();
        const int px = len > 0.0 ? (int) (proc.getRefPositionSec() / len * getWidth()) : -1;
        const bool listening = proc.isListeningToReference();
        const int sec = (int) proc.getRefPositionSec();
        if (px != lastPx || listening != lastListening || sec != lastSec)
        {
            lastPx = px; lastListening = listening; lastSec = sec;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff1c1d21));
        g.fillRoundedRectangle (r, 4.0f);
        auto glass = r.reduced (3.0f);
        g.setColour (theme::displayBg);
        g.fillRoundedRectangle (glass, 3.0f);

        const double len = proc.getRefLengthSec();
        if (peaks.empty() || len <= 0.0)
        {
            g.setFont (fonts::mono (12.0f));
            g.setColour (theme::creamDark);
            g.drawText ("REFERENCE: carica un file", glass, juce::Justification::centred, false);
            return;
        }

        const int w = (int) glass.getWidth(), h = (int) glass.getHeight();
        if (image.isNull() || image.getWidth() != w || image.getHeight() != h)
        {
            image = juce::Image (juce::Image::ARGB, w, h, true);
            juce::Graphics ig (image);
            const float mid = h * 0.5f;
            const int nb = (int) peaks.size();
            ig.setColour (theme::segOn.withAlpha (0.85f));
            for (int x = 0; x < w; ++x)
            {
                const int b0 = x * nb / w, b1 = juce::jmax (b0 + 1, (x + 1) * nb / w);
                float m = 0.0f;
                for (int b = b0; b < juce::jmin (nb, b1); ++b) m = juce::jmax (m, peaks[(size_t) b]);
                const float a = juce::jmin (1.0f, m) * (mid - 1.0f);
                ig.drawVerticalLine (x, mid - a, mid + a + 1.0f);
            }
        }
        const bool listening = proc.isListeningToReference();
        g.setOpacity (listening ? 1.0f : 0.55f);
        g.drawImageAt (image, (int) glass.getX(), (int) glass.getY());
        g.setOpacity (1.0f);

        const double pos = proc.getRefPositionSec();
        const float px = glass.getX() + (float) (pos / len) * glass.getWidth();
        g.setColour (theme::orange);
        g.drawLine (px, glass.getY(), px, glass.getBottom(), 2.0f);

        auto t = [] (double sec) { return juce::String ((int) sec / 60) + ":" + juce::String ((int) sec % 60).paddedLeft ('0', 2); };
        g.setFont (fonts::mono (11.0f));
        g.setColour (theme::cream);
        g.drawText (t (pos) + " / " + t (len), glass.reduced (4.0f, 1.0f), juce::Justification::topRight, false);
        g.setColour (listening ? theme::orange : theme::creamDark);
        g.drawText (listening ? "IN ASCOLTO: REF" : "REF", glass.reduced (4.0f, 1.0f), juce::Justification::topLeft, false);
    }

    void mouseDown (const juce::MouseEvent& e) override { seek (e.x); }
    void mouseDrag (const juce::MouseEvent& e) override { seek (e.x); }

    std::function<void()> onSeek;

private:
    void seek (int x)
    {
        const double len = proc.getRefLengthSec();
        if (len <= 0.0) return;
        proc.setRefPositionSec (juce::jlimit (0.0, 1.0, (double) (x - 3) / juce::jmax (1, getWidth() - 6)) * len);
        proc.setListenToReference (true);
        if (onSeek) onSeek();
        repaint();
    }

    MasterProcessor& proc;
    std::vector<float> peaks;
    juce::Image image;
    int lastPx = -2, lastSec = -1;
    bool lastListening = false;
};

//==============================================================================
MasterSurface::MasterSurface (MasterProcessor& p)
    : proc (p), refStrip (std::make_unique<ReferenceStrip> (p))
{
    setSize (baseWidth, baseHeight);

    for (auto* b : { &loadRefButton, &learnButton, &analyseButton, &abButton, &matchButton, &resetButton })
        addAndMakeVisible (b);

    loadRefButton.setTooltip ("Carica il brano di riferimento (WAV, AIFF, FLAC, MP3...). Puoi anche trascinarlo qui.");
    analyseButton.setTooltip ("Analizza un bounce del TUO brano invece di usare LEARN.");
    learnButton.setTooltip ("Premi LEARN e fai suonare il tuo brano nella DAW (almeno 20-30 s, meglio tutto). Premi di nuovo per finire.");
    abButton.setTooltip ("Ascolta il reference al posto dell'uscita del plugin, per il confronto A/B.");
    matchButton.setTooltip ("Durante la riproduzione: regola DRIVE perche' la loudness integrata in uscita sia uguale al reference.");
    resetButton.setTooltip ("Azzera la misura della loudness integrata in uscita.");
    learnButton.setClickingTogglesState (false);
    abButton.setClickingTogglesState (true);
    matchButton.getProperties().set ("style", "big");

    loadRefButton.onClick = [this] { chooseFile (true); };
    analyseButton.onClick = [this] { chooseFile (false); };
    learnButton.onClick = [this]
    {
        const bool start = ! proc.isLearning();
        proc.setLearning (start);
        learnButton.setToggleState (start, juce::dontSendNotification);
        status (start ? "> LEARN attivo: fai suonare il tuo brano nella DAW..." : "> LEARN completato.");
        if (! start && proc.lastError.isNotEmpty()) { status ("!" + proc.lastError); proc.lastError.clear(); }
    };
    abButton.onClick = [this]
    {
        if (abButton.getToggleState() && ! proc.hasReferenceAudio())
        {
            abButton.setToggleState (false, juce::dontSendNotification);
            status ("!Carica prima un reference.");
            return;
        }
        proc.setListenToReference (abButton.getToggleState());
    };
    matchButton.onClick = [this]
    {
        if (proc.matchLoudnessNow()) status ("> DRIVE regolato sulla loudness del reference. Continua a riprodurre per verificare.");
        else status ("!Serve un reference e qualche secondo di riproduzione prima di MATCH.");
    };
    resetButton.onClick = [this] { proc.resetOutputMeter(); };

    addAndMakeVisible (refName);
    refName.fontHeight = 15.0f;
    refName.setLines ({ "NESSUN REFERENCE - premi CARICA REF o trascina un file" });

    setupKnob (inKnob, "input", "Guadagno d'ingresso");
    setupKnob (outKnob, "output", "Livello d'uscita (dopo il limiter)");
    setupKnob (mixKnob, "mix", "Dry/Wet");
    setupKnob (boostKnob, "boost", "BOOST: aggiunge volume (fino a +6 dB) e saturazione morbida, a gusto personale");

    bypassButton.setClickingTogglesState (true);
    bypassButton.setTooltip ("Bypass: ascolta il segnale originale (compensato in latenza)");
    addAndMakeVisible (bypassButton);
    buttonAttachments.push_back (std::make_unique<ButtonAttachment> (proc.params, "bypass", bypassButton));

    refStrip->onSeek = [this] { abButton.setToggleState (true, juce::dontSendNotification); };
    addAndMakeVisible (*refStrip);

    addAndMakeVisible (refPanel);
    for (auto* d : { &refLufs, &refTp, &refLra, &refPlr })
        addAndMakeVisible (d);
    refLufs.setCaption ("LUFS INTEGRATI");
    refTp.setCaption ("TRUE PEAK");
    refLra.setCaption ("LRA");
    refPlr.setCaption ("PLR");
    addAndMakeVisible (refInfo);
    refInfo.fontHeight = 13.0f;

    addAndMakeVisible (spectrum);
    spectrum.caption = "REF (crema)  -  TUO BRANO (rosso)  -  USCITA (ciano)  -  EQ (arancio)";
    spectrum.setRange (-36.0f, 12.0f);
    spectrum.showZeroLine = true;

    addAndMakeVisible (loudPanel);
    addAndMakeVisible (needle);
    for (auto* d : { &outShort, &outInt, &targetLufs })
        addAndMakeVisible (d);
    outShort.setCaption ("SHORT-TERM");
    outInt.setCaption ("INTEGRATI");
    targetLufs.setCaption ("TARGET");
    targetLufs.setColour (theme::amber);

    for (auto* pnl : { &eqPanel, &compPanel, &widthPanel, &limPanel, &outPanel })
        addAndMakeVisible (pnl);

    setupKnob (eqKnob, "eqAmount", "Quanto applicare la curva di match EQ");
    setupKnob (compKnob, "compAmount", "Compressione 'glue' (soglia e rapporto automatici dal tuo brano)");
    setupKnob (widthKnob, "widthAmount", "Quanto avvicinare l'immagine stereo (3 bande) al reference");
    setupKnob (driveKnob, "drive", "Guadagno nel limiter: e' cio' che porta la loudness al livello del reference");
    setupKnob (ceilingKnob, "ceiling", "Tetto true-peak del limiter (dBTP)");

    setupToggle (eqOn, "ON", "eqOn");
    setupToggle (compOn, "ON", "compOn");
    setupToggle (widthOn, "ON", "widthOn");
    setupToggle (limOn, "ON", "limOn");
    setupToggle (bassMono, "BASS MONO", "bassMono");
    bassMono.setTooltip ("Rende mono le frequenze sotto i 200 Hz");

    for (auto* t : { &eqMoves, &compInfo, &widthInfo })
    {
        addAndMakeVisible (t);
        t->fontHeight = 12.5f;
    }
    addAndMakeVisible (compGr);
    addAndMakeVisible (limGr);
    compGr.setCaption ("GR");
    limGr.setCaption ("GR");
    addAndMakeVisible (scope);
    addAndMakeVisible (outL);
    addAndMakeVisible (outR);
    outL.setCaption ("L");
    outR.setCaption ("R");
    addAndMakeVisible (driveDisplay);
    driveDisplay.setCaption ("DRIVE dB");
    driveDisplay.setColour (theme::amber);
    addAndMakeVisible (corrLed);

    addAndMakeVisible (statusLine);
    statusLine.fontHeight = 14.0f;
    status ("> ALPHA MONSTER MASTER v" AM_VERSION_STRING " pronto.");
    status ("> 1) CARICA REF   2) LEARN o ANALIZZA FILE   3) MATCH");

    fifoL.resize (8192);
    fifoR.resize (8192);
    ring.assign (8192, 0.0f);
    fftData.assign (16384, 0.0f);
    liveBands.fill (-100.0f);

    refStrip->toFront (false);   // above the Loudness panel
    proc.onProfilesChanged = [this] { updateProfiles(); refStripPeaksMissing = true; };
    updateProfiles();
    startTimerHz (30);
}

MasterSurface::~MasterSurface()
{
    proc.onProfilesChanged = nullptr;
}

void MasterSurface::setupKnob (juce::Slider& s, const juce::String& id, const juce::String& tooltip, bool bipolar)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    s.setTooltip (tooltip);
    s.getProperties().set ("bipolar", bipolar);
    s.setDoubleClickReturnValue (true, (double) proc.params.getParameter (id)->convertFrom0to1 (proc.params.getParameter (id)->getDefaultValue()));
    addAndMakeVisible (s);
    sliderAttachments.push_back (std::make_unique<SliderAttachment> (proc.params, id, s));
}

void MasterSurface::setupToggle (juce::ToggleButton& b, const juce::String& text, const juce::String& id)
{
    b.setButtonText (text);
    addAndMakeVisible (b);
    buttonAttachments.push_back (std::make_unique<ButtonAttachment> (proc.params, id, b));
}

void MasterSurface::status (const juce::String& line)
{
    statusLine.addLine (line, 50);
}

//==============================================================================
void MasterSurface::paint (juce::Graphics& g)
{
    // all of this is static artwork: render once, then just blit it
    backgroundCache.draw (g, getLocalBounds(), true, [this] (juce::Graphics& bg)
    {
        auto r = getLocalBounds().toFloat();
        AlphaLookAndFeel::drawBodyBackground (bg, r);

        // header strip
        auto header = r.removeFromTop (78.0f);
        bg.setColour (theme::headerBg);
        bg.fillRoundedRectangle (header.reduced (6.0f, 6.0f), 8.0f);
        bg.setColour (juce::Colours::black.withAlpha (0.5f));
        bg.drawRoundedRectangle (header.reduced (6.0f, 6.0f), 8.0f, 1.5f);
        AlphaLookAndFeel::drawLogo (bg, juce::Rectangle<float> (18.0f, 14.0f, 380.0f, 50.0f), "Master  -  reference mastering");

        // knob legends in header
        AlphaLookAndFeel::drawLegend (bg, "BOOST", juce::Rectangle<float> (944, 8, 56, 14), juce::Justification::centred, 13.0f, theme::orange);
        AlphaLookAndFeel::drawLegend (bg, "IN", juce::Rectangle<float> (1002, 8, 56, 14), juce::Justification::centred, 13.0f);
        AlphaLookAndFeel::drawLegend (bg, "OUT", juce::Rectangle<float> (1060, 8, 56, 14), juce::Justification::centred, 13.0f);
        AlphaLookAndFeel::drawLegend (bg, "MIX", juce::Rectangle<float> (1118, 8, 56, 14), juce::Justification::centred, 13.0f);

        // screws
        for (auto pt : { juce::Point<float> (8, 8), juce::Point<float> ((float) baseWidth - 8, 8),
                         juce::Point<float> (8, (float) baseHeight - 8), juce::Point<float> ((float) baseWidth - 8, (float) baseHeight - 8) })
            AlphaLookAndFeel::drawScrew (bg, pt, 4.5f);

    });
}

void MasterSurface::paintOverChildren (juce::Graphics& g)
{
    auto legendLeft = [&g] (juce::Component& c, const juce::String& t)
    {
        auto b = c.getBounds().toFloat();
        AlphaLookAndFeel::drawLegend (g, t, b.withWidth (70.0f).withX (b.getX() - 8.0f).withHeight (14.0f),
                                      juce::Justification::centredLeft, 13.0f);
    };
    legendLeft (eqKnob, "QUANTITA'");
    legendLeft (compKnob, "GLUE");
    legendLeft (widthKnob, "MATCH");
    legendLeft (driveKnob, "DRIVE");
    legendLeft (ceilingKnob, "CEILING");
}

void MasterSurface::resized()
{
    // header
    loadRefButton.setBounds (420, 16, 110, 26);
    learnButton.setBounds (536, 16, 80, 26);
    analyseButton.setBounds (622, 16, 120, 26);
    abButton.setBounds (748, 16, 110, 26);
    refName.setBounds (420, 45, 516, 24);
    bypassButton.setBounds (864, 16, 72, 26);
    boostKnob.setBounds (944, 20, 56, 56);
    inKnob.setBounds (1002, 20, 56, 56);
    outKnob.setBounds (1060, 20, 56, 56);
    mixKnob.setBounds (1118, 20, 56, 56);

    // row 1
    refPanel.setBounds (12, 86, 290, 300);
    {
        auto c = refPanel.getBounds().reduced (12, 8).withTrimmedTop (26);
        refLufs.setBounds (c.removeFromTop (78).reduced (30, 0));
        c.removeFromTop (8);
        auto row = c.removeFromTop (60);
        const int w = row.getWidth() / 3;
        refTp.setBounds (row.removeFromLeft (w).reduced (4, 0));
        refLra.setBounds (row.removeFromLeft (w).reduced (4, 0));
        refPlr.setBounds (row.reduced (4, 0));
        c.removeFromTop (8);
        refInfo.setBounds (c);
    }

    spectrum.setBounds (312, 86, 540, 300);

    loudPanel.setBounds (862, 86, 306, 300);
    {
        auto c = loudPanel.getBounds().reduced (12, 8).withTrimmedTop (26);
        needle.setBounds (c.removeFromTop (86).reduced (34, 0));
        c.removeFromTop (6);
        refStrip->setBounds (c.removeFromTop (44));
        c.removeFromTop (6);
        auto row = c.removeFromTop (58);
        const int w = row.getWidth() / 3;
        outShort.setBounds (row.removeFromLeft (w).reduced (3, 0));
        outInt.setBounds (row.removeFromLeft (w).reduced (3, 0));
        targetLufs.setBounds (row.reduced (3, 0));
        c.removeFromTop (6);
        auto buttons = c.removeFromTop (42);
        matchButton.setBounds (buttons.removeFromLeft (180).reduced (2));
        resetButton.setBounds (buttons.reduced (6, 6));
    }

    // row 2: modules
    const int y = 396, h = 252, gap = 10, w = (baseWidth - 24 - 4 * gap) / 5;
    int x = 12;
    for (auto* pnl : { &eqPanel, &compPanel, &widthPanel, &limPanel, &outPanel })
    {
        pnl->setBounds (x, y, w, h);
        x += w + gap;
    }

    {
        auto c = eqPanel.getBounds().reduced (10, 8).withTrimmedTop (26);
        auto top = c.removeFromTop (110);
        eqOn.setBounds (top.removeFromLeft (52).withSizeKeepingCentre (52, 22));
        eqKnob.setBounds (top.reduced (8, 0));
        c.removeFromTop (6);
        eqMoves.setBounds (c);
    }
    {
        auto c = compPanel.getBounds().reduced (10, 8).withTrimmedTop (26);
        auto top = c.removeFromTop (110);
        compOn.setBounds (top.removeFromLeft (52).withSizeKeepingCentre (52, 22));
        compGr.setBounds (top.removeFromRight (22));
        compKnob.setBounds (top.reduced (6, 0));
        c.removeFromTop (6);
        compInfo.setBounds (c);
    }
    {
        auto c = widthPanel.getBounds().reduced (10, 8).withTrimmedTop (26);
        auto top = c.removeFromTop (110);
        auto toggles = top.removeFromLeft (92);
        toggles.removeFromTop (18);
        widthOn.setBounds (toggles.removeFromTop (30).withSizeKeepingCentre (92, 22));
        bassMono.setBounds (toggles.removeFromTop (30).withSizeKeepingCentre (92, 22));
        widthKnob.setBounds (top.reduced (2, 0));
        c.removeFromTop (6);
        widthInfo.setBounds (c);
    }
    {
        auto c = limPanel.getBounds().reduced (10, 8).withTrimmedTop (26);
        auto top = c.removeFromTop (48);
        limOn.setBounds (top.removeFromLeft (60).withSizeKeepingCentre (60, 22));
        driveDisplay.setBounds (top.removeFromRight (110));
        c.removeFromTop (6);
        limGr.setBounds (c.removeFromRight (22));
        auto knobs = c;
        driveKnob.setBounds (knobs.removeFromTop (knobs.getHeight() / 2).reduced (10, 0));
        ceilingKnob.setBounds (knobs.reduced (16, 2));
    }
    {
        auto c = outPanel.getBounds().reduced (10, 8).withTrimmedTop (28);
        corrLed.setBounds (c.removeFromBottom (20));
        c.removeFromBottom (4);
        scope.setBounds (c.removeFromBottom (112).withSizeKeepingCentre (112, 112));
        c.removeFromBottom (4);
        outL.setBounds (c.removeFromLeft (c.getWidth() / 2).withSizeKeepingCentre (26, c.getHeight()));
        outR.setBounds (c.withSizeKeepingCentre (26, c.getHeight()));
    }

    statusLine.setBounds (12, 658, baseWidth - 24, 52);
}

//==============================================================================
void MasterSurface::chooseFile (bool reference)
{
    chooser = std::make_unique<juce::FileChooser> (reference ? "Scegli il brano di riferimento" : "Scegli il tuo brano (bounce)",
                                                   juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                   supportedFileWildcard());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, reference] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        if (reference) proc.loadReferenceFile (f);
        else           proc.analyseOwnTrackFile (f);
        status ("> Analisi in corso: " + f.getFileName());
    });
}

void MasterSurface::filesDropped (const juce::StringArray& files, int, int)
{
    if (files.isEmpty()) return;
    const juce::File f (files[0]);
    const bool own = juce::ModifierKeys::getCurrentModifiers().isShiftDown();
    if (own) proc.analyseOwnTrackFile (f);
    else     proc.loadReferenceFile (f);
    status ("> Analisi in corso: " + f.getFileName() + (own ? " (tuo brano)" : " (reference)"));
}

//==============================================================================
void MasterSurface::updateProfiles()
{
    const auto& ref = proc.getReference();
    const auto& own = proc.getLearned();

    if (ref.valid)
    {
        refName.setLines ({ "REF: " + proc.getReferenceName() + "   (" + juce::String (ref.durationSec / 60.0f, 1) + " min)" });
        refLufs.setText (juce::String (ref.integratedLufs, 1));
        refTp.setText (juce::String (ref.truePeakDb, 1));
        refLra.setText (juce::String (ref.loudnessRange, 1));
        refPlr.setText (juce::String (ref.plrDb, 1));
        targetLufs.setText (juce::String (ref.integratedLufs, 1));

        juce::StringArray info;
        info.add ("Max short-term " + juce::String (ref.maxShortTermLufs, 1) + " LUFS");
        info.add ("Crest " + juce::String (ref.crestDb, 1) + " dB   Tilt " + juce::String (ref.tiltDbPerOct, 1) + " dB/oct");
        info.add ("Immagine: " + ref.widthText() + "  (" + juce::String (juce::roundToInt (ref.width * 100)) + "%)");
        info.add ("Larghezza L/M/H " + juce::String (juce::roundToInt (ref.regionWidth[0] * 100)) + "/"
                  + juce::String (juce::roundToInt (ref.regionWidth[1] * 100)) + "/" + juce::String (juce::roundToInt (ref.regionWidth[2] * 100)) + " %");
        info.add ("Energia L/M/H " + juce::String (juce::roundToInt (ref.regionEnergy[0] * 100)) + "/"
                  + juce::String (juce::roundToInt (ref.regionEnergy[1] * 100)) + "/" + juce::String (juce::roundToInt (ref.regionEnergy[2] * 100)) + " %");
        info.add ("Correlazione " + juce::String (ref.correlation, 2));
        refInfo.setLines (info);
    }
    else
    {
        for (auto* d : { &refLufs, &refTp, &refLra, &refPlr, &targetLufs }) d->setText ("----");
        refInfo.setLines ({ "Carica un reference:", "il brano che vuoi", "far 'suonare' come", "il tuo master." });
    }

    // EQ moves
    if (ref.valid && own.valid)
    {
        auto moves = describeCurve (proc.getEqCurve(), 1.0f, 6);
        if (moves.isEmpty()) moves.add ("Bilanciamento gia' simile");
        moves.insert (0, "Correzioni (100%):");
        eqMoves.setLines (moves);

        const float crestDiff = (own.truePeakDb - own.integratedLufs) - ref.plrDb;
        compInfo.setLines ({ "Tuo PLR  " + juce::String (own.truePeakDb - own.integratedLufs, 1) + " dB",
                             "Ref PLR  " + juce::String (ref.plrDb, 1) + " dB",
                             crestDiff > 2.0f ? "Il tuo brano e' piu'" : "Dinamica simile:",
                             crestDiff > 2.0f ? "dinamico: alza GLUE" : "GLUE leggero basta" });

        const auto side = proc.getSideGainsDb();
        auto pct = [] (float w) { return juce::String (juce::roundToInt (w * 100)); };
        widthInfo.setLines ({ "LARGHEZZA   REF  TUO",
                              "LOW         " + pct (ref.regionWidth[0]).paddedLeft (' ', 3) + "  " + pct (own.regionWidth[0]).paddedLeft (' ', 3),
                              "MID         " + pct (ref.regionWidth[1]).paddedLeft (' ', 3) + "  " + pct (own.regionWidth[1]).paddedLeft (' ', 3),
                              "HIGH        " + pct (ref.regionWidth[2]).paddedLeft (' ', 3) + "  " + pct (own.regionWidth[2]).paddedLeft (' ', 3),
                              "Side dB  " + juce::String (side[0], 1) + " / " + juce::String (side[1], 1) + " / " + juce::String (side[2], 1) });
    }
    else
    {
        eqMoves.setLines ({ ref.valid ? "Ora LEARN o" : "Serve un reference", ref.valid ? "ANALIZZA FILE" : "e il tuo brano", "per calcolare", "la curva." });
        compInfo.setLines ({ "Soglia e rapporto", "si adattano al", "tuo brano." });
        widthInfo.setLines ({ "Immagine stereo", "per 3 bande:", "200 Hz / 4 kHz" });
    }

    forceStaticSpectrum = true;
    updateSpectrum();
    refStrip->refreshPeaks();
}

void MasterSurface::updateSpectrum()
{
    const auto& centres = bandCentres();
    std::vector<float> freqs (centres.begin(), centres.end());
    const auto& ref = proc.getReference();
    const auto& own = proc.getLearned();

    // static layer (reference, your song, EQ): rebuilt only when something changed
    bool staticChanged = forceStaticSpectrum;
    forceStaticSpectrum = false;
    if (ref.valid && own.valid)
    {
        const float amount = proc.params.getRawParameterValue ("eqAmount")->load();
        const auto curve = proc.getEqCurve();
        if (amount != eqRespAmount || curve != eqRespCurve || eqRespF.empty())
        {
            eqRespAmount = amount;
            eqRespCurve = curve;
            eqRespF.clear();
            eqRespDb.clear();
            for (float hz = 20.0f; hz <= 20000.0f; hz *= 1.06f)
            {
                eqRespF.push_back (hz);
                eqRespDb.push_back (proc.getEqResponseDb (hz));
            }
            staticChanged = true;
        }
    }

    if (staticChanged)
    {
        std::vector<SpectrumScreen::Curve> curves;
        if (ref.valid)
        {
            auto d = displayNormalise (ref.bandDb);
            curves.push_back ({ freqs, std::vector<float> (d.begin(), d.end()), theme::cream, 2.0f, true, "REFERENCE" });
        }
        if (own.valid)
        {
            auto d = displayNormalise (own.bandDb);
            curves.push_back ({ freqs, std::vector<float> (d.begin(), d.end()), theme::ledRed, 1.6f, false, "TUO BRANO" });
        }
        if (ref.valid && own.valid)
            curves.push_back ({ eqRespF, eqRespDb, theme::orange, 2.2f, false, "EQ" });
        spectrum.liveLegend = { {}, {}, theme::crtTrace, 1.4f, false, "USCITA" };
        spectrum.setCurves (std::move (curves));
    }

    // live output curve
    if (liveBands[17] > -99.0f)
    {
        auto d = displayNormalise (liveBands);
        spectrum.setLiveCurve ({ freqs, std::vector<float> (d.begin(), d.end()), theme::crtTrace, 1.4f, false, "USCITA" });
    }
}

void MasterSurface::refreshAll()
{
    updateProfiles();
    timerCallback();
}

void MasterSurface::timerCallback()
{
    // meters
    const auto& m = proc.meters;
    const auto& ref = proc.getReference();
    const float st = m.outShortTerm.load();
    if (frameCounter % 3 == 0)   // numbers at 10 Hz: readable and cheaper
    {
        outShort.setText (fmt (st));
        outInt.setText (fmt (proc.getOutputIntegratedLufs()));
    }
    needle.setValue (ref.valid && st > -69.0f ? st - ref.integratedLufs : -12.0f);
    compGr.setLevel (m.compGr.load());
    limGr.setLevel (m.limGr.load());
    outL.setLevel (m.outPeakLDb.load());
    outR.setLevel (m.outPeakRDb.load());
    const float corr = m.correlation.load();
    scope.setCorrelation (corr);
    corrLed.setOn (corr > -0.1f);
    corrLed.setLabel (corr > -0.1f ? "FASE OK  " + juce::String (corr, 2) : "FASE!  " + juce::String (corr, 2));
    driveDisplay.setText (juce::String (proc.params.getRawParameterValue ("drive")->load(), 1));

    // learn status
    if (proc.isLearning())
    {
        learnButton.setButtonText ("STOP " + juce::String ((int) proc.getLearnSeconds()) + "s");
        learnButton.setToggleState (true, juce::dontSendNotification);
    }
    else
    {
        learnButton.setButtonText ("LEARN");
        learnButton.setToggleState (false, juce::dontSendNotification);
    }

    const bool busyNow = proc.isBusy();
    if (busyNow && ! wasBusy) status ("> " + proc.getBusyText() + "...");
    if (! busyNow && wasBusy) status ("> Analisi completata.");
    wasBusy = busyNow;
    if (proc.lastError.isNotEmpty() && proc.lastError != lastErrorShown)
    {
        status ("!" + proc.lastError);
        lastErrorShown = proc.lastError;
        proc.lastError.clear();
    }
    abButton.setToggleState (proc.isListeningToReference(), juce::dontSendNotification);
    if (proc.getRefLengthSec() > 0.0 && refStripPeaksMissing)
    {
        refStrip->refreshPeaks();
        refStripPeaksMissing = proc.getReferencePeaks().empty();
    }
    refStrip->tick();

    // scope & live spectrum
    const int got = proc.readScopeSamples (fifoL.data(), fifoR.data(), (int) fifoL.size());
    const bool spectrumFrame = (++frameCounter % 2) == 0;   // live spectrum at 15 fps is plenty
    if (got > 0)
        scope.pushSamples (fifoL.data(), fifoR.data(), got);
    if (got > 0)
    {
        for (int i = 0; i < got; ++i)
        {
            ring[(size_t) ringPos] = 0.5f * (fifoL[(size_t) i] + fifoR[(size_t) i]);
            ringPos = (ringPos + 1) % (int) ring.size();
        }

        if (! spectrumFrame) return;
        std::fill (fftData.begin(), fftData.end(), 0.0f);
        const int N = (int) ring.size();
        for (int i = 0; i < N; ++i)
        {
            const float w = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) N);
            fftData[(size_t) i] = ring[(size_t) ((ringPos + i) % N)] * w;
        }
        fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

        const double fs = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
        const double binHz = fs / N;
        const auto& centres = bandCentres();
        for (int b = 0; b < kNumBands; ++b)
        {
            const double lo = centres[(size_t) b] * std::pow (2.0, -1.0 / 6.0), hi = centres[(size_t) b] * std::pow (2.0, 1.0 / 6.0);
            double sum = 0.0; int cnt = 0;
            for (int k = juce::jmax (1, (int) std::ceil (lo / binHz)); k < N / 2 && k * binHz < hi; ++k)
            {
                sum += (double) fftData[(size_t) k] * fftData[(size_t) k];
                ++cnt;
            }
            if (cnt == 0)
            {
                const int k = juce::jlimit (1, N / 2 - 1, (int) std::round (centres[(size_t) b] / binHz));
                sum = (double) fftData[(size_t) k] * fftData[(size_t) k];
                cnt = 1;
            }
            const float db = (float) (10.0 * std::log10 ((sum / cnt) * (hi - lo) + 1.0e-20));
            liveBands[(size_t) b] = liveBands[(size_t) b] < -99.0f ? db : 0.85f * liveBands[(size_t) b] + 0.15f * db;
        }
        updateSpectrum();
    }
}

//==============================================================================
MasterEditor::MasterEditor (MasterProcessor& p)
    : AudioProcessorEditor (p), surface (p)
{
    surface.setLookAndFeel (&lnf);
    addAndMakeVisible (surface);
    setResizable (true, true);
    setResizeLimits (MasterSurface::baseWidth * 6 / 10, MasterSurface::baseHeight * 6 / 10,
                     MasterSurface::baseWidth * 2, MasterSurface::baseHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) MasterSurface::baseWidth / MasterSurface::baseHeight);
    setSize (MasterSurface::baseWidth, MasterSurface::baseHeight);
}

MasterEditor::~MasterEditor()
{
    surface.setLookAndFeel (nullptr);
}

void MasterEditor::resized()
{
    const float scale = juce::jmin ((float) getWidth() / MasterSurface::baseWidth, (float) getHeight() / MasterSurface::baseHeight);
    surface.setTransform (juce::AffineTransform::scale (scale));
    surface.setBounds (0, 0, MasterSurface::baseWidth, MasterSurface::baseHeight);
}

} // namespace am
