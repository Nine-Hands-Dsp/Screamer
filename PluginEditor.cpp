#include "PluginEditor.h"
#include "BinaryData.h"
#include "Layout.h"

using namespace juce;

namespace
{
    // repere 760 x 958 (fond 2x), positions generees par tools/make_art.py dans Layout.h
    const Rectangle<float> presetRect = layout::presetRect;

    const float rotStart = MathConstants<float>::pi * (7.0f / 6.0f);    // -150 degres (7 h)
    const float rotEnd   = MathConstants<float>::pi * (17.0f / 6.0f);   // +150 degres (5 h)

    const Colour inkCream (0xffece2cc);     // serigraphie creme du visuel
    const Colour accent (0xffff4a36);       // rouge de la LED
    const Colour panel (0xff160607);        // fond de l'ecran et de la barre (rouge tres sombre)

    const char* const valueIds[] = { "drive", "tone", "level", "active", "gate" };
    constexpr int numValueIds = 5;
}

//==============================================================================
// POTARDS : repere creme arrondi (de 0,42 a 0,90 du rayon), lumiere fixe en haut a gauche
//==============================================================================
bool ScreamerKnob::hitTest (int x, int y)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    return c.getDistanceFrom ({ (float) x, (float) y }) <= getWidth() * 0.5f;
}

void ScreamerKnobLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h,
                                                float pos, float startAngle, float endAngle, Slider&)
{
    const auto c = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).getCentre();
    const float R = (float) jmin (w, h) * 0.5f;
    const float a = startAngle + pos * (endAngle - startAngle);
    const Point<float> dir (std::sin (a), -std::cos (a));
    const Point<float> p0 = c + dir * (0.42f * R), p1 = c + dir * (0.90f * R);
    const float lw = jmax (1.4f, 0.062f * R);
    Path line; line.startNewSubPath (p0); line.lineTo (p1);
    // ombre tres fine (le repere est peint, a peine en relief), lumiere en haut a gauche
    g.setColour (Colours::black.withAlpha (0.45f));
    g.strokePath (line, PathStrokeType (lw * 1.15f, PathStrokeType::curved, PathStrokeType::rounded),
                  AffineTransform::translation (R * 0.010f, R * 0.014f));
    const float lightFacing = 0.5f + 0.5f * std::cos (a + MathConstants<float>::pi * 0.25f);
    g.setColour (inkCream.withMultipliedBrightness (0.94f + 0.06f * lightFacing));
    g.strokePath (line, PathStrokeType (lw, PathStrokeType::curved, PathStrokeType::rounded));
}

//==============================================================================
// FOOTSWITCH (fonctionnement d'Echoflex)
//==============================================================================
FootSwitchArea::FootSwitchArea (RangedAudioParameter& p)
    : attachment (p, [this] (float v) { value = v > 0.5f; repaint(); })
{
    attachment.sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

bool FootSwitchArea::hitTest (int x, int y)
{
    // zone d'appui circulaire : le bouton et l'ecrou (le sprite contient aussi l'ombre)
    const auto c = getLocalBounds().toFloat().getCentre();
    return c.getDistanceFrom ({ (float) x, (float) y }) <= (float) getWidth() * (layout::footR * 1.35f / layout::fsS);
}

void FootSwitchArea::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    if (ledLevel > 0.003f && reflection.isValid())
    {
        g.setOpacity (ledLevel);
        g.drawImage (reflection, b);
        g.setOpacity (1.0f);
    }
    if (pressed)
    {
        // bouton assombri tant qu'on appuie (disque noir a 25 %)
        const float r = b.getWidth() * (layout::footR / layout::fsS) * 0.98f;
        const auto c = b.getCentre();
        g.setColour (Colours::black.withAlpha (0.25f));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    }
}

void FootSwitchArea::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); return; }
    pressed = true;
    repaint();
    attachment.setValueAsCompleteGesture (value ? 0.0f : 1.0f);    // bascule des l'appui
    if (onUserChange) onUserChange();
}

void FootSwitchArea::mouseUp (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    pressed = false;
    repaint();
}

//==============================================================================
// EDITEUR
//==============================================================================
ScreamerAudioProcessorEditor::ScreamerAudioProcessorEditor (ScreamerAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      footswitch (*p.apvts.getParameter ("active"))
{
    background = ImageCache::getFromMemory (BinaryData::background_png, BinaryData::background_pngSize);
    glow       = ImageCache::getFromMemory (BinaryData::glow_red_png, BinaryData::glow_red_pngSize);
    ledOn      = ImageCache::getFromMemory (BinaryData::led_on_png, BinaryData::led_on_pngSize);
    footswitch.reflection = ImageCache::getFromMemory (BinaryData::fs_refl_png, BinaryData::fs_refl_pngSize);
    labelFace = Typeface::createSystemTypefaceFor (BinaryData::PoppinsMedium_ttf, BinaryData::PoppinsMedium_ttfSize);
    boldFace  = Typeface::createSystemTypefaceFor (BinaryData::PoppinsBold_ttf, BinaryData::PoppinsBold_ttfSize);
    lightFace = Typeface::createSystemTypefaceFor (BinaryData::PoppinsLight_ttf, BinaryData::PoppinsLight_ttfSize);
    if (auto xml = XmlDocument::parse (String::fromUTF8 (BinaryData::NineHandsLogo_svg, BinaryData::NineHandsLogo_svgSize)))
        logo = Drawable::createFromSVG (*xml);
    buildPrint();
    menuLnf.f = { lightFace, labelFace, boldFace };
    glowPc = NineHandsGlow::percent (JucePlugin_Name);
    setLookAndFeel (&menuLnf);             // menus (et sous-menus) au design d'Octopus

    // index des commandes = learnDef du processeur (0-2 potards, 3 footswitch)
    rightClickFwd.callback = [this] (Component* c)
    {
        int idx = -1;
        for (int i = 0; i < ScreamerAudioProcessor::numKnobs; ++i)
            if (c == &knobs[i]) idx = i;
        showContextMenu (idx);
    };

    for (int i = 0; i < ScreamerAudioProcessor::numKnobs; ++i)
    {
        auto& s = knobs[i];
        s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (rotStart, rotEnd, true);
        s.setMouseDragSensitivity (220);
        s.setDoubleClickReturnValue (true, 5.0);
        s.setLookAndFeel (&lnf);
        s.setMouseCursor (MouseCursor::PointingHandCursor);
        s.addMouseListener (&rightClickFwd, false);
        s.onDragStart = [this] { proc.currentPreset = -1; };
        addAndMakeVisible (s);
        knobAtt[i] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ScreamerAudioProcessor::knobId (i), s);
    }

    footswitch.onRightClick = [this] { showContextMenu (3); };
    addAndMakeVisible (footswitch);

    for (int i = 0; i < numValueIds; ++i) lastValues[i] = proc.raw (valueIds[i]);
    lastPresetCounter = proc.presetCounter.load();
    lastPreset = buildPresetLine();
    lastMidiCount = proc.midiCounter.load();
    ledLevel = proc.rawAt (ScreamerAudioProcessor::rActive) > 0.5f ? 1.0f : 0.0f;

    // Taille par defaut = taille minimale (impossible de reduire en dessous), proportions bloquees
    const int defaultW = roundToInt ((float) defaultH * baseW / baseH);
    setResizable (true, true);
    setResizeLimits (defaultW, defaultH, roundToInt ((float) maxH * baseW / baseH), maxH);
    hostLock.setLimits (defaultW, defaultH, roundToInt ((float) maxH * baseW / baseH), maxH);
    if (auto* cons = getConstrainer())
        cons->setFixedAspectRatio ((double) baseW / (double) baseH);
    setOpaque (true);                      // anti-gel : l'hote ne redessine jamais ce qui est derriere la fenetre
    setSize (defaultW, defaultH);
    // taille des nouvelles fenetres : celle choisie dans le menu « Default size (new windows) »
    setScaledHeight (sizeHeight (NineHandsWindow::openIndex (JucePlugin_Name, proc.uiSizeIdx.load(), numSizes)));   // taille du projet, sinon taille par defaut
    rebuildCaches();
    startTimerHz (30);
}

ScreamerAudioProcessorEditor::~ScreamerAudioProcessorEditor()
{
    stopTimer();
    for (auto& s : knobs) { s.removeMouseListener (&rightClickFwd); s.setLookAndFeel (nullptr); }
    setLookAndFeel (nullptr);
}

//==============================================================================
int ScreamerAudioProcessorEditor::sizeHeight (int idx)
{
    const int h[numSizes] = { (int) defaultH, roundToInt (refH * 0.75f), (int) refH };
    return h[jlimit (0, numSizes - 1, idx)];
}

void ScreamerAudioProcessorEditor::setScaledHeight (int h)
{
    h = jlimit ((int) defaultH, (int) maxH, h);
    setSize (roundToInt ((float) h * baseW / baseH), h);
    hostLock.enforce();
}

Rectangle<int> ScreamerAudioProcessorEditor::scaled (Rectangle<float> r) const
{
    const float s = (float) getHeight() / baseH;
    return r.transformedBy (AffineTransform::scale (s)).getSmallestIntegerContainer();
}

float ScreamerAudioProcessorEditor::physicalScale() const
{
    if (forcedScale > 0.0f) return forcedScale;
    return jlimit (1.0f, 4.0f, (float) Component::getApproximateScaleFactorForComponent (this));
}

void ScreamerAudioProcessorEditor::showStatus() { statusUntil = Time::getMillisecondCounterHiRes() + 2500.0; }

// message bref a la place du nom du preset
void ScreamerAudioProcessorEditor::say (const String& text)
{
    learnLine = text;
    learnLineUntil = statusUntil = Time::getMillisecondCounterHiRes() + 1800.0;
    lastPresetCounter = proc.presetCounter.load();
}

//==============================================================================
// Caches d'affichage : fond et calque lumineux a la taille de la fenetre (reconstruits par le timer seulement)
//==============================================================================
void ScreamerAudioProcessorEditor::rebuildCaches (float sc)
{
    if (sc <= 0.0f) sc = cacheScale > 0.0f ? cacheScale : physicalScale();
    const int w = getWidth(), h = getHeight();
    if (w <= 0 || h <= 0) return;
    if (w == cacheW && h == cacheH && std::abs (sc - cacheScale) < 0.01f && bgScaled.isValid()) return;
    cacheW = w; cacheH = h; cacheScale = sc;
    const int pw = roundToInt ((float) w * sc), ph = roundToInt ((float) h * sc);
    bgScaled = (pw >= background.getWidth()) ? background : background.rescaled (pw, ph, Graphics::highResamplingQuality);
    const float s = (float) h / baseH;
    const int gpx = roundToInt (layout::glowRect.getWidth() * s * sc);
    glowS = (gpx >= glow.getWidth()) ? glow : glow.rescaled (gpx, gpx, Graphics::highResamplingQuality);
    repaint();
}

void ScreamerAudioProcessorEditor::resized()
{
    // anti-gel : jamais de setSize ici ; les limites du constrainer suffisent
    for (int i = 0; i < ScreamerAudioProcessor::numKnobs; ++i)
    {
        const auto c = layout::knobPos[i]; const float r = layout::knobR[i];
        knobs[i].setBounds (scaled ({ c.x - r, c.y - r, r * 2.0f, r * 2.0f }));
    }
    const float fr = layout::fsS * 0.5f;
    footswitch.setBounds (scaled ({ layout::fsPos.x - fr, layout::fsPos.y - fr, fr * 2.0f, fr * 2.0f }));
    resizeSettle = 4;
}

//==============================================================================
// Anti-gel v2 (NINE HANDS | DSP) :
//  1. moteur de rendu logiciel force sur Windows, applique a chaque nouvelle fenetre hote (peer)
//     et reverifie toutes les secondes, jamais en boucle ;
//  2. aucun calcul lourd dans paint() : caches reconstruits par le timer seulement ;
//  3. chien de garde : redessin demande non servi en 1,5 s -> moteur de rendu reapplique, tout redessine ;
//  4. cote audio : aucun appel a l'hote ni allocation depuis le thread audio (voir PluginProcessor).
//==============================================================================
void ScreamerAudioProcessorEditor::useSoftwareRenderer()
{
    auto* peer = getPeer();
    if (peer != lastPeer) { lastPeer = peer; repaint(); }
   #if JUCE_WINDOWS
    if (peer != nullptr)
    {
        int sw = peer->getAvailableRenderingEngines().indexOf ("Software Renderer");
        if (sw < 0) sw = 0;
        if (peer->getCurrentRenderingEngine() != sw) peer->setCurrentRenderingEngine (sw);
    }
   #endif
}

void ScreamerAudioProcessorEditor::parentHierarchyChanged() { useSoftwareRenderer(); hostLock.track (*this); }
void ScreamerAudioProcessorEditor::visibilityChanged()      { useSoftwareRenderer(); if (isShowing()) repaint(); }

void ScreamerAudioProcessorEditor::askRepaint (Rectangle<int> r)
{
    if (repaintAskedMs <= 0.0) repaintAskedMs = Time::getMillisecondCounterHiRes();
    repaint (r);
}

//==============================================================================
String ScreamerAudioProcessorEditor::buildStatusLine() const
{
    const int i = lastChanged;
    if (i < 0) return {};
    const String id = valueIds[i];
    const float v = proc.raw (valueIds[i]);
    if (i < 3)          return id + "  " + String (roundToInt (v * 10.0f)) + " %";
    if (id == "gate")   return "noise gate " + ScreamerAudioProcessor::gateNames()[jlimit (0, 3, roundToInt (v))].toLowerCase();
    return v > 0.5f ? "effect on" : "bypass";
}

String ScreamerAudioProcessorEditor::buildPresetLine() const
{
    String s = proc.presets.line (proc.currentPreset.load(), ScreamerAudioProcessor::getNumFactoryPresets(),
                                  [] (int i) { return "P" + String (i + 1) + "  " + ScreamerAudioProcessor::getFactoryPreset (i).name; });
    return s;
}

//==============================================================================
void ScreamerAudioProcessorEditor::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
    if (getPeer() != lastPeer || now - lastRendererCheckMs > 1000.0) { lastRendererCheckMs = now; useSoftwareRenderer(); }
    hostLock.track (*this);
    sizeKeeper.tick (*this, getHeight(), [this] { return sizeHeight (NineHandsWindow::openIndex (JucePlugin_Name, proc.uiSizeIdx.load(), numSizes)); }, [this] (int h) { setScaledHeight (h); });

    if (resizeSettle > 0 && --resizeSettle == 0) rebuildCaches();
    else if (resizeSettle == 0 && now - lastScaleCheckMs > 250.0)
    {
        lastScaleCheckMs = now;
        const float sc = physicalScale();
        if (std::abs (sc - cacheScale) > 0.01f) rebuildCaches (sc);
    }

    if (repaintAskedMs > 0.0 && isShowing() && now - repaintAskedMs > 1500.0 && lastPaintMs < repaintAskedMs)
    {
        repaintAskedMs = 0.0; lastPeer = nullptr;
        useSoftwareRenderer(); repaint();
    }

    int changed = -1, numChanged = 0;
    for (int i = 0; i < numValueIds; ++i)
    {
        const float v = proc.raw (valueIds[i]);
        if (std::abs (v - lastValues[i]) > 1.0e-4f) { lastValues[i] = v; changed = i; ++numChanged; }
    }
    const int pcount = proc.presetCounter.load();
    if (pcount != lastPresetCounter) { lastPresetCounter = pcount; numChanged = 0; statusUntil = learnLineUntil = 0.0; }       // preset charge : son nom tout de suite
    if (numChanged == 1)
    {
        lastChanged = changed; showStatus(); learnLineUntil = 0.0;
        if (changed < 3) proc.currentPreset = NineHandsPresets::editedIndex;       // reglage du preset : son nom reste affiche, suivi de « * »
    }
    for (int i = 0; i < ScreamerAudioProcessor::numKnobs; ++i)
        if (knobs[i].isMouseButtonDown()) { lastChanged = i; showStatus(); learnLineUntil = 0.0; }

    // MIDI Learn : attente puis confirmation 2 s dans la ligne d'etat
    const int lt = proc.learnTarget.load();
    const int learned = proc.lastLearned.exchange (-1);
    if (learned >= 0)
    {
        learnLine = String (ScreamerAudioProcessor::learnDef (learned).name) + " = CC " + String (proc.ccMap[learned].load());
        learnLineUntil = now + 2000.0;
        statusUntil = jmax (statusUntil, learnLineUntil);
    }
    else if (lt >= 0)
    {
        learnLine = String (CharPointer_UTF8 ("MIDI LEARN  \xc2\xb7  ")) + String (ScreamerAudioProcessor::learnDef (lt).name);
        learnLineUntil = now + 200.0;
        statusUntil = jmax (statusUntil, now + 200.0);
    }
    const int mc = proc.midiCounter.load();
    if (mc != lastMidiCount) { lastMidiCount = mc; midiFlash = 8; }
    if (midiFlash > 0) --midiFlash;

    // clic droit > Glow intensity : reglage commun a toutes les fenetres, relu toutes les 3 s (jamais dans paint)
    if (now - lastGlowReadMs > 3000.0)
    {
        lastGlowReadMs = now;
        const int pc = NineHandsGlow::percent (JucePlugin_Name);
        if (pc != glowPc) setGlowPercent (pc);
    }

    // LED rouge = effet actif ; fondu 0,45 a l'allumage / 0,28 a l'extinction
    const bool on = proc.rawAt (ScreamerAudioProcessor::rActive) > 0.5f;
    ledLevel += ((on ? 1.0f : 0.0f) - ledLevel) * (on ? 0.45f : 0.28f);
    if (ledLevel < 0.003f) ledLevel = 0.0f;
    if (ledLevel > 0.997f) ledLevel = 1.0f;
    if (std::abs (ledLevel - drawnLed) > 0.004f)
    {
        drawnLed = ledLevel;
        footswitch.ledLevel = ledLevel * glowAmt();
        askRepaint (scaled (layout::glowRect));
        footswitch.repaint();
    }

    const auto l1 = (learnLineUntil > 0.0 && now < learnLineUntil + 800.0 ? learnLine : buildStatusLine()), pl = buildPresetLine();
    statusAlpha = now < statusUntil && l1.isNotEmpty() ? 1.0f : 0.0f;       // la ligne d'etat remplace le nom du preset (sans fondu, jamais d'ecran vide) ; les fleches restent
    const bool textChanged = l1 != lastLine1;
    lastLine1 = l1;
    if (std::abs (statusAlpha - drawnStatus) > 0.003f || (statusAlpha > 0.0f && textChanged))
    {
        drawnStatus = statusAlpha;
        askRepaint (scaled (presetRect.expanded (3.0f)));
    }
    if (pl != lastPreset || hoverZone != drawnHover || midiFlash > 0)
    {
        lastPreset = pl; drawnHover = hoverZone;
        askRepaint (scaled (presetRect.expanded (3.0f)));
    }
}

//==============================================================================
void ScreamerAudioProcessorEditor::drawLed (Graphics& g)
{
    const float level = ledLevel;
    if (level <= 0.003f) return;
    // la facade recoit la lumiere de la LED (calque alpha precalcule : seule la lumiere ajoutee)
    if (glowS.isValid()) { g.setOpacity (level * glowAmt()); g.drawImage (glowS, layout::glowRect); }   // halo (clic droit > Glow intensity)
    // lentille allumee (photo de LED rouge du kit)
    const auto c = layout::ledPos;
    const float hs = layout::ledS * 0.5f;
    if (ledOn.isValid()) { g.setOpacity (level); g.drawImage (ledOn, { c.x - hs, c.y - hs, hs * 2.0f, hs * 2.0f }); }
    g.setOpacity (1.0f);
    // tres leger halo optique autour de la lentille
    const float hr = 20.0f;
    ColourGradient halo (accent.withAlpha (0.30f * level * glowAmt()), c.x, c.y, accent.withAlpha (0.0f), c.x + hr, c.y, true);
    halo.addColour (0.4, accent.withAlpha (0.08f * level * glowAmt()));
    g.setGradientFill (halo);
    g.fillEllipse (c.x - hr, c.y - hr, hr * 2.0f, hr * 2.0f);
}


// Pastille unique (regle NINE HANDS | DSP) : barre de presets au repos ; des qu'un reglage bouge, la ligne d'etat
// prend sa place en fondu croise (meme pastille, meme police, aucun saut), puis s'efface ~2,5 s apres le dernier mouvement.
void ScreamerAudioProcessorEditor::drawPresetBar (Graphics& g)
{
    const auto r = presetRect;
    g.setColour (panel.withAlpha (0.80f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (inkCream.withAlpha (hoverZone != 0 ? 0.55f : 0.28f));
    g.drawRoundedRectangle (r.reduced (0.6f), r.getHeight() * 0.5f, 1.2f);
    const Font f (FontOptions (labelFace).withHeight (layout::presetFont));
    const float aw = 34.0f;
    auto arrow = [&] (Rectangle<float> ar, bool left, bool hot)
    {
        Path p; const auto c = ar.getCentre(); const float sz = 6.0f;
        if (left) p.addTriangle (c.x + sz * 0.6f, c.y - sz, c.x + sz * 0.6f, c.y + sz, c.x - sz * 0.8f, c.y);
        else      p.addTriangle (c.x - sz * 0.6f, c.y - sz, c.x - sz * 0.6f, c.y + sz, c.x + sz * 0.8f, c.y);
        g.setColour (inkCream.withAlpha (hot ? 1.0f : 0.6f));
        g.fillPath (p);
    };
    arrow (r.withWidth (aw), true, hoverZone == 1);
    arrow (r.withTrimmedLeft (r.getWidth() - aw), false, hoverZone == 3);
    const bool status = statusAlpha > 0.0f;                    // la ligne d'etat remplace le nom du preset entre les fleches
    g.setFont (f);
    g.setColour ((midiFlash > 0 ? Colour (0xffff8a70) : inkCream).withAlpha (status ? 1.0f : hoverZone == 2 ? 1.0f : 0.9f));
    g.drawFittedText (status ? lastLine1.toUpperCase() : lastPreset, r.reduced (aw, 0.0f).toNearestInt(), Justification::centred, 1, 0.6f);
}

//==============================================================================
// Serigraphie vectorielle : construite une fois en chemins (unites du plugin), remplie a l'echelle de la fenetre
//==============================================================================
void ScreamerAudioProcessorEditor::buildPrint()
{
    printPath.clear();
    for (const auto& t : layout::texts)
    {
        const Typeface::Ptr face = t.font == 1 ? boldFace : (t.font == 2 ? lightFace : labelFace);
        const Font font (FontOptions (face).withPointHeight (t.em));
        const String s (t.s);
        float total = 0.0f;
        for (int i = 0; i < s.length(); ++i)
            total += GlyphArrangement::getStringWidth (font, String::charToString (s[i])) + (i > 0 ? t.track : 0.0f);
        const float base = (font.getAscent() - font.getDescent()) * 0.5f;     // centre vertical entre ascendante et descendante
        GlyphArrangement ga;
        float x = -total * 0.5f;
        for (int i = 0; i < s.length(); ++i)
        {
            const String ch = String::charToString (s[i]);
            ga.addLineOfText (font, ch, x, base);
            x += GlyphArrangement::getStringWidth (font, ch) + t.track;
        }
        Path p; ga.createPath (p);
        p.applyTransform (AffineTransform::rotation (-t.rot * MathConstants<float>::pi / 180.0f).translated (t.x, t.y));
        printPath.addPath (p);
    }
    for (const auto& d : layout::dots)  printPath.addEllipse (d.x - d.r, d.y - d.r, d.r * 2.0f, d.r * 2.0f);
    for (const auto& r : layout::rules) printPath.addRectangle (r);
}

void ScreamerAudioProcessorEditor::drawPrint (Graphics& g)
{
    g.setColour (inkCream);
    g.fillPath (printPath);
    if (logo != nullptr)
    {
        const auto vb = logo->getDrawableBounds();
        const float w = layout::logoW, h = w * vb.getHeight() / jmax (1.0f, vb.getWidth());
        logo->drawWithin (g, { layout::logoPos.x - w * 0.5f, layout::logoPos.y - h * 0.5f, w, h }, RectanglePlacement::centred, 0.92f);
    }
}

void ScreamerAudioProcessorEditor::paint (Graphics& g)
{
    lastPaintMs = Time::getMillisecondCounterHiRes();
    repaintAskedMs = 0.0;
    g.fillAll (Colour (0xff111112));          // autour des jacks : le fond de l'image est transparent
    // anti-gel : aucun rescale ici, on dessine le cache existant (ou l'original en attendant le timer)
    const Image& bg = bgScaled.isValid() ? bgScaled : background;
    g.setImageResamplingQuality (&bg == &background ? Graphics::highResamplingQuality : Graphics::lowResamplingQuality);
    if (bg.isValid()) g.drawImage (bg, getLocalBounds().toFloat());

    const float s = (float) getHeight() / baseH;
    g.addTransform (AffineTransform::scale (s));
    g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
    drawPrint (g);
    drawLed (g);
    drawPresetBar (g);
}

//==============================================================================
// Souris : barre de presets (fleches = precedent / suivant, nom = menu deroulant), clic droit = menu
//==============================================================================
static int presetZoneAt (Point<float> p)
{
    if (! presetRect.contains (p)) return 0;
    if (p.x < presetRect.getX() + 34.0f) return 1;
    if (p.x > presetRect.getRight() - 34.0f) return 3;
    return 2;
}

void ScreamerAudioProcessorEditor::mouseMove (const MouseEvent& e)
{
    const float s = (float) getHeight() / baseH;
    hoverZone = presetZoneAt (e.position / s);
    setMouseCursor (hoverZone != 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void ScreamerAudioProcessorEditor::mouseExit (const MouseEvent&) { hoverZone = 0; }

void ScreamerAudioProcessorEditor::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showContextMenu(); return; }
    const float s = (float) getHeight() / baseH;
    if (presetRect.contains (e.position / s)) statusUntil = learnLineUntil = 0.0;       // la ligne d'etat ne bloque pas les clics
    switch (presetZoneAt (e.position / s))
    {
        case 1: stepPreset (-1); break;
        case 2: showPresetMenu(); break;
        case 3: stepPreset (1); break;
        default: break;
    }
}

void ScreamerAudioProcessorEditor::stepPreset (int delta)
{
    userPresets.step (delta, proc.currentPreset.load(), ScreamerAudioProcessor::getNumFactoryPresets(), [this] (int i) { proc.applyFactoryPreset (i); });
}

void ScreamerAudioProcessorEditor::showPresetMenu()
{
    PopupMenu m;
    m.setLookAndFeel (&menuLnf);
    NineHandsMenu::addHeader (m, menuLnf.f, NineHandsMenu::icoPreset, accent, "Presets", buildPresetLine());
    m.addSectionHeader ("Factory Presets");
    for (int i = 0; i < ScreamerAudioProcessor::getNumFactoryPresets(); ++i)
        NineHandsMenu::addItem (m, 100 + i, String (i + 1) + ". " + ScreamerAudioProcessor::getFactoryPreset (i).name, NineHandsMenu::icoDot, true, proc.currentPreset.load() == i);
    m.addSeparator();
    userPresets.add (m, proc.currentPreset.load());
    m.showMenuAsync (NineHandsWindow::centredOn (m, menuLnf, localAreaToGlobal (scaled (presetRect))),
        [safe = Component::SafePointer<ScreamerAudioProcessorEditor> (this)] (int r)
        {
            if (safe == nullptr || r == 0 || safe->userPresets.handle (r)) return;
            auto& pr = safe->proc;
            if      (r >= 100 && r < 200) pr.applyFactoryPreset (r - 100);
        });
}

void ScreamerAudioProcessorEditor::handleMidiMenu (int r)
{
    if (r >= 1000 && r < 1000 + ScreamerAudioProcessor::numLearn)      proc.learnTarget.store (r - 1000);
    else if (r >= 1100 && r < 1100 + ScreamerAudioProcessor::numLearn) proc.ccMap[r - 1100].store (-1);
    else if (r == 1200) proc.learnTarget.store (-1);
    else if (r == 1201) { proc.learnTarget.store (-1); proc.resetMidiMap(); }
}

void ScreamerAudioProcessorEditor::setGlowPercent (int pc)
{
    glowPc = NineHandsGlow::sanitize (pc);
    drawnLed = -1.0f;                       // le timer redessine la LED et le reflet du footswitch
}

PopupMenu ScreamerAudioProcessorEditor::buildContextMenu (int learnIdx)
{
    using namespace NineHandsMenu;
    PopupMenu menu;
    menu.setLookAndFeel (&menuLnf);
    auto ccText = [this] (int i)
    {
        const int cc = proc.ccMap[i].load();
        return cc >= 0 ? "CC " + String (cc) : String ("Not Assigned");
    };
    const int lt = proc.learnTarget.load();
    if (learnIdx >= 0)
    {
        // menu d'une commande (tronc commun) : en-tete, MIDI Learn, Clear MIDI, Cancel MIDI learn
        const String name = ScreamerAudioProcessor::learnDef (learnIdx).name;
        addHeader (menu, menuLnf.f, learnIdx < 3 ? icoKnob : icoPedal, accent, name, "MIDI: " + ccText (learnIdx));
        menu.addItem (1000 + learnIdx, "MIDI Learn: " + name, true, lt == learnIdx);
        menu.addItem (1100 + learnIdx, "Clear MIDI: " + name, proc.ccMap[learnIdx].load() >= 0);
        menu.addItem (1200, "Cancel MIDI Learn", lt >= 0);
        return menu;
    }

    addHeader (menu, menuLnf.f, icoPedal, accent, "Screamer", "Overdrive  v" + String (JucePlugin_VersionString));
    PopupMenu factory;
    for (int i = 0; i < ScreamerAudioProcessor::getNumFactoryPresets(); ++i)
        NineHandsMenu::addItem (factory, 100 + i, String (i + 1) + ". " + ScreamerAudioProcessor::getFactoryPreset (i).name, NineHandsMenu::icoDot, true, proc.currentPreset.load() == i);
    menu.addSubMenu ("Factory Presets", factory);
    userPresets.add (menu, proc.currentPreset.load());
    menu.addSeparator();

    PopupMenu settings;
    const int gNow = jlimit (0, 3, roundToInt (proc.rawAt (ScreamerAudioProcessor::rGate)));
    const char* gateNames[4] = { "Off (default)", "Light", "Medium", "Strong" };
    settings.addSectionHeader ("Noise Gate");
    for (int i = 0; i < 4; ++i) NineHandsMenu::addItem (settings, 50 + i, gateNames[i], i == 0 ? icoDot : icoGate, true, gNow == i);
    menu.addSubMenu ("Settings", settings);
    menu.addSeparator();

    PopupMenu midi;
    midi.addSectionHeader ("MIDI Learn");
    for (int i = 0; i < ScreamerAudioProcessor::numLearn; ++i)
        NineHandsMenu::addItem (midi, 1000 + i, "Learn: " + String (ScreamerAudioProcessor::learnDef (i).name) + " (" + ccText (i) + ")", (i == 3) ? NineHandsMenu::icoSwitch : NineHandsMenu::icoMidi, true, lt == i);
    midi.addSeparator();
    midi.addItem (1200, "Cancel MIDI Learn", lt >= 0);
    midi.addItem (1201, "Clear All MIDI Assignments");
    menu.addSubMenu ("MIDI", midi);
    menu.addSeparator();

    const char* names[numSizes] = { "60 %", "75 %", "100 %" };
    const int heights[numSizes] = { sizeHeight (0), sizeHeight (1), sizeHeight (2) };
    menu.addSubMenu ("Plugin Size", NineHandsWindow::sizeMenu (JucePlugin_Name, numSizes, names, heights, getHeight()));
    menu.addSubMenu ("Glow Intensity", NineHandsWindow::glowMenu (glowPc));
    return menu;
}

void ScreamerAudioProcessorEditor::showContextMenu (int learnIdx)
{
    auto menu = buildContextMenu (learnIdx);
    menu.showMenuAsync (PopupMenu::Options().withMousePosition(),       // menu clic droit : toujours la ou l'on clique
        [safe = Component::SafePointer<ScreamerAudioProcessorEditor> (this)] (int r)
        {
            if (safe == nullptr || r == 0 || safe->userPresets.handle (r)) return;
            auto& ed = *safe;
            auto& pr = ed.proc;
            int inst = pr.uiSizeIdx.load();
            const int sz = NineHandsWindow::handleSize (r, JucePlugin_Name, numSizes, inst);
            if (sz >= 0) { pr.uiSizeIdx = inst; ed.setScaledHeight (ed.sizeHeight (sz)); return; }
            if (const int pc = NineHandsWindow::handleGlow (r, JucePlugin_Name))
            {
                ed.setGlowPercent (pc);
                ed.say ("Glow  " + String (pc) + " %");
                return;
            }
            if      (r == NineHandsWindow::idLatch)     pr.setParamValue ("midiFsMode", 0.0f);
            else if (r == NineHandsWindow::idMomentary) pr.setParamValue ("midiFsMode", 1.0f);
            else if (r >= 50 && r <= 53) pr.setParamValue ("gate", (float) (r - 50));
            else if (r >= 100 && r < 200) pr.applyFactoryPreset (r - 100);
            else if (r >= 1000) ed.handleMidiMenu (r);
        });
}
