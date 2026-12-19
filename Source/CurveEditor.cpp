#include "CurveEditor.h"

using namespace juce;

namespace
{
    constexpr float kPointHit = 9.f;
    constexpr float kSegHit   = 8.f;
}

CurveEditor::CurveEditor (CurveDuckAudioProcessor& p) : proc (p)
{
    setWantsKeyboardFocus (true);
}

//==============================================================================
Point<float> CurveEditor::toPx (float x, float y) const
{
    auto pl = plot();
    return { pl.getX() + x * pl.getWidth(), pl.getBottom() - y * pl.getHeight() };
}

Point<float> CurveEditor::fromPx (Point<float> p) const
{
    auto pl = plot();
    return { jlimit (0.f, 1.f, (p.x - pl.getX()) / pl.getWidth()),
             jlimit (0.f, 1.f, (pl.getBottom() - p.y) / pl.getHeight()) };
}

Point<float> CurveEditor::snapped (Point<float> n) const
{
    if (snapOn)
    {
        n.x = std::round (n.x * 16.f) / 16.f;
        n.y = std::round (n.y * 8.f) / 8.f;
    }
    return { jlimit (0.f, 1.f, n.x), jlimit (0.f, 1.f, n.y) };
}

int CurveEditor::hitPoint (Point<float> px) const
{
    int best = -1;
    float bestD = kPointHit;
    const auto& pts = proc.curve.pts;
    for (int i = 0; i < (int) pts.size(); ++i)
    {
        const float d = toPx (pts[(size_t) i].x, pts[(size_t) i].y).getDistanceFrom (px);
        if (d < bestD)
        {
            bestD = d;
            best = i;
        }
    }
    return best;
}

int CurveEditor::hitSegment (Point<float> px) const
{
    const auto& m = proc.curve;
    if (m.pts.size() < 2)
        return -1;

    const float gt = proc.getGlobalTension();
    const float w = plot().getWidth();
    const float x = fromPx (px).x;

    float best = kSegHit;
    float bestX = -1.f;

    for (int k = -8; k <= 8; ++k)
    {
        const float xs = jlimit (0.f, 1.f, x + (float) k / w);
        const float d = toPx (xs, m.evaluate (xs, gt)).getDistanceFrom (px);
        if (d < best)
        {
            best = d;
            bestX = xs;
        }
    }

    if (bestX < 0.f)
        return -1;

    size_t i = 0;
    while (i + 2 < m.pts.size() && bestX > m.pts[i + 1].x)
        ++i;
    return (int) i;
}

void CurveEditor::updateHover (Point<float> px)
{
    hoverPoint = hitPoint (px);
    hoverSeg = hoverPoint >= 0 ? -1 : hitSegment (px);

    if (drawMode)
        setMouseCursor (MouseCursor::CrosshairCursor);
    else if (hoverPoint >= 0)
        setMouseCursor (MouseCursor::PointingHandCursor);
    else if (hoverSeg >= 0)
        setMouseCursor (MouseCursor::UpDownResizeCursor);
    else
        setMouseCursor (MouseCursor::NormalCursor);
}

void CurveEditor::movePoint (int idx, Point<float> n)
{
    auto& pts = proc.curve.pts;
    if (idx < 0 || idx >= (int) pts.size())
        return;

    auto& p = pts[(size_t) idx];
    p.y = jlimit (0.f, 1.f, n.y);

    if (idx > 0 && idx < (int) pts.size() - 1)
    {
        const float lo = pts[(size_t) idx - 1].x + 0.002f;
        const float hi = pts[(size_t) idx + 1].x - 0.002f;
        if (lo <= hi)
            p.x = jlimit (lo, hi, n.x);
    }
    edited();
}

void CurveEditor::edited()
{
    proc.curveEdited();
}

//==============================================================================
void CurveEditor::pushUndo()
{
    undoStack.push_back (proc.curve.pts);
    if (undoStack.size() > 100)
        undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void CurveEditor::undo()
{
    if (undoStack.empty())
        return;
    redoStack.push_back (proc.curve.pts);
    proc.curve.pts = undoStack.back();
    undoStack.pop_back();
    edited();
}

void CurveEditor::redo()
{
    if (redoStack.empty())
        return;
    undoStack.push_back (proc.curve.pts);
    proc.curve.pts = redoStack.back();
    redoStack.pop_back();
    edited();
}

void CurveEditor::mirrorCurve()
{
    pushUndo();
    proc.curve.mirror();
    edited();
}

void CurveEditor::invertCurve()
{
    pushUndo();
    proc.curve.invert();
    edited();
}

void CurveEditor::loadPoints (const std::vector<CurvePoint>& newPts)
{
    pushUndo();
    proc.curve.pts = newPts;
    proc.curve.sanitise();
    edited();
}

bool CurveEditor::keyPressed (const KeyPress& k)
{
    if (k.getModifiers().isCommandDown())
    {
        const auto c = k.getKeyCode();
        if (c == 'Z' && ! k.getModifiers().isShiftDown()) { undo(); return true; }
        if (c == 'Y' || (c == 'Z' && k.getModifiers().isShiftDown())) { redo(); return true; }
    }
    return false;
}

//==============================================================================
void CurveEditor::mouseMove (const MouseEvent& e) { updateHover (e.position); }

void CurveEditor::mouseExit (const MouseEvent&)
{
    hoverPoint = hoverSeg = -1;
}

void CurveEditor::mouseDown (const MouseEvent& e)
{
    grabKeyboardFocus();
    const auto p = e.position;
    auto& m = proc.curve;
    dragPoint = bendSeg = -1;
    stroke.clear();

    // Rechtsklick: Punkt löschen / Segment-Krümmung zurücksetzen
    if (e.mods.isRightButtonDown())
    {
        const int hp = hitPoint (p);
        if (hp > 0 && hp < (int) m.pts.size() - 1)
        {
            pushUndo();
            m.removePoint (hp);
            edited();
        }
        else
        {
            const int hs = hitSegment (p);
            if (hs >= 0 && std::abs (m.pts[(size_t) hs].tension) > 1.0e-4f)
            {
                pushUndo();
                m.pts[(size_t) hs].tension = 0.f;
                edited();
            }
        }
        return;
    }

    // Freihand-Modus
    if (drawMode)
    {
        drawing = true;
        stroke.push_back (fromPx (p));
        return;
    }

    const int hp = hitPoint (p);
    if (hp >= 0)
    {
        dragPoint = hp;
        dragUndoPushed = false;
        downPos = p;
        return;
    }

    const int hs = hitSegment (p);
    if (hs >= 0)
    {
        bendSeg = hs;
        bendStartT = m.pts[(size_t) hs].tension;
        downPos = p;
        bendMoved = bendUndoPushed = false;
        return;
    }

    // Leerer Bereich: neuen Punkt setzen und gleich weiterziehen
    pushUndo();
    const auto n = snapped (fromPx (p));
    const int idx = m.insertPoint (n.x, n.y);
    if (idx >= 0)
    {
        dragPoint = idx;
        dragUndoPushed = true;
        edited();
    }
}

void CurveEditor::mouseDrag (const MouseEvent& e)
{
    auto& m = proc.curve;

    if (drawing)
    {
        stroke.push_back (fromPx (e.position));
        return;
    }

    if (dragPoint >= 0 && dragPoint < (int) m.pts.size())
    {
        if (! dragUndoPushed)
        {
            if (e.getDistanceFromDragStart() <= 2)
                return;
            pushUndo();
            dragUndoPushed = true;
        }
        movePoint (dragPoint, snapped (fromPx (e.position)));
        return;
    }

    if (bendSeg >= 0 && bendSeg + 1 < (int) m.pts.size())
    {
        if (e.getDistanceFromDragStart() > 3)
            bendMoved = true;

        if (bendMoved)
        {
            auto& a = m.pts[(size_t) bendSeg];
            const auto& b = m.pts[(size_t) bendSeg + 1];
            if (std::abs (b.y - a.y) < 0.001f)
                return;

            if (! bendUndoPushed)
            {
                // Undo-Snapshot mit ursprünglicher Krümmung
                const float cur = a.tension;
                a.tension = bendStartT;
                pushUndo();
                a.tension = cur;
                bendUndoPushed = true;
            }

            const float sign = b.y > a.y ? 1.f : -1.f;
            const float dy = e.position.y - downPos.y;
            a.tension = jlimit (-1.f, 1.f, bendStartT + sign * dy / 90.f);
            edited();
        }
    }
}

void CurveEditor::mouseUp (const MouseEvent& e)
{
    auto& m = proc.curve;

    if (drawing)
    {
        drawing = false;
        if (stroke.size() >= 2)
        {
            pushUndo();
            m.applyFreehand (stroke);
            edited();
        }
        stroke.clear();
        return;
    }

    // Klick (ohne Ziehen) auf die Linie: Punkt direkt auf die Kurve setzen
    if (bendSeg >= 0 && ! bendMoved && ! e.mods.isRightButtonDown())
    {
        auto n = fromPx (downPos);
        n.x = snapped (n).x;
        n.y = snapOn ? snapped (n).y : m.evaluate (n.x, proc.getGlobalTension());
        pushUndo();
        if (m.insertPoint (n.x, n.y) >= 0)
            edited();
        else if (! undoStack.empty())
            undoStack.pop_back();
    }

    dragPoint = bendSeg = -1;
    updateHover (e.position);
}

void CurveEditor::mouseDoubleClick (const MouseEvent& e)
{
    auto& m = proc.curve;
    const int hp = hitPoint (e.position);
    if (hp > 0 && hp < (int) m.pts.size() - 1)
    {
        pushUndo();
        m.removePoint (hp);
        dragPoint = -1;
        edited();
    }
}

//==============================================================================
void CurveEditor::tick()
{
    const auto& pts = proc.curve.pts;
    if (glow.size() != pts.size())
        glow.assign (pts.size(), 0.f);

    for (size_t i = 0; i < glow.size(); ++i)
    {
        const float target = ((int) i == hoverPoint || (int) i == dragPoint) ? 1.f : 0.f;
        glow[i] += (target - glow[i]) * 0.25f;
    }
    repaint();
}

void CurveEditor::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto pl = plot();
    const float gt = proc.getGlobalTension();
    const auto& m = proc.curve;

    // Panel
    ColourGradient bg (Neon::panel.brighter (0.05f), 0.f, bounds.getY(), Neon::bg, 0.f, bounds.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (bounds.reduced (1.f), 12.f);
    g.setColour (Neon::line);
    g.drawRoundedRectangle (bounds.reduced (1.f), 12.f, 1.2f);

    Graphics::ScopedSaveState clipState (g);
    {
        Path clip;
        clip.addRoundedRectangle (bounds.reduced (2.f), 11.f);
        g.reduceClipRegion (clip);
    }

    // Raster
    for (int i = 0; i <= 16; ++i)
    {
        const float x = pl.getX() + pl.getWidth() * (float) i / 16.f;
        g.setColour (Colours::white.withAlpha (i % 4 == 0 ? 0.10f : 0.04f));
        g.drawVerticalLine ((int) x, pl.getY(), pl.getBottom());
    }
    for (int j = 0; j <= 4; ++j)
    {
        const float y = pl.getY() + pl.getHeight() * (float) j / 4.f;
        g.setColour (Colours::white.withAlpha ((j == 0 || j == 4) ? 0.12f : 0.05f));
        g.drawHorizontalLine ((int) y, pl.getX(), pl.getRight());
    }

    g.setFont (Neon::font (10.f));
    g.setColour (Neon::dim);
    g.drawText ("100 %", Rectangle<float> (pl.getX() + 4, pl.getY() + 2, 40, 12), Justification::left);
    g.drawText ("0 %", Rectangle<float> (pl.getX() + 4, pl.getBottom() - 14, 40, 12), Justification::left);

    // Live-Wellenform (Eingang violett, Ausgang cyan), pro Zyklusposition
    {
        const int n = CurveDuckAudioProcessor::kNumBins;
        const float bw = pl.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const float vi = std::pow (jlimit (0.f, 1.f, proc.inBins[(size_t) i].load (std::memory_order_relaxed)), 0.6f);
            const float vo = std::pow (jlimit (0.f, 1.f, proc.outBins[(size_t) i].load (std::memory_order_relaxed)), 0.6f);
            const float x = pl.getX() + (float) i * bw;
            g.setColour (Neon::violet.withAlpha (0.16f));
            g.fillRect (Rectangle<float> (x, pl.getBottom() - vi * pl.getHeight() * 0.95f, bw + 0.6f, vi * pl.getHeight() * 0.95f));
            g.setColour (Neon::cyan.withAlpha (0.20f));
            g.fillRect (Rectangle<float> (x, pl.getBottom() - vo * pl.getHeight() * 0.95f, bw + 0.6f, vo * pl.getHeight() * 0.95f));
        }
    }

    // Kurve: Fläche, Glow, Linie
    const auto path = m.toPath (pl, gt, 2.f);

    Path fill (path);
    fill.lineTo (pl.getRight(), pl.getBottom());
    fill.lineTo (pl.getX(), pl.getBottom());
    fill.closeSubPath();
    g.setGradientFill (ColourGradient (Neon::cyan.withAlpha (0.28f), 0.f, pl.getY(),
                                       Neon::violet.withAlpha (0.03f), 0.f, pl.getBottom(), false));
    g.fillPath (fill);

    const ColourGradient lineGrad (Neon::cyan, pl.getX(), 0.f, Neon::violet, pl.getRight(), 0.f, false);
    const float widths[] = { 12.f, 7.f, 4.f };
    const float alphas[] = { 0.07f, 0.12f, 0.22f };
    for (int i = 0; i < 3; ++i)
    {
        auto glowGrad = lineGrad;
        glowGrad.multiplyOpacity (alphas[i]);
        g.setGradientFill (glowGrad);
        g.strokePath (path, PathStrokeType (widths[i], PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setGradientFill (lineGrad);
    g.strokePath (path, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));

    // Hover-Segment hervorheben
    if (hoverSeg >= 0 && hoverSeg + 1 < (int) m.pts.size() && ! drawMode)
    {
        Path seg;
        const float x0 = m.pts[(size_t) hoverSeg].x, x1 = m.pts[(size_t) hoverSeg + 1].x;
        for (int k = 0; k <= 24; ++k)
        {
            const float x = x0 + (x1 - x0) * (float) k / 24.f;
            const auto p = toPx (x, m.evaluate (x, gt));
            if (k == 0) seg.startNewSubPath (p); else seg.lineTo (p);
        }
        g.setColour (Colours::white.withAlpha (0.5f));
        g.strokePath (seg, PathStrokeType (3.f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // Punkte
    if (! drawMode)
    {
        for (size_t i = 0; i < m.pts.size(); ++i)
        {
            const auto c = toPx (m.pts[i].x, m.pts[i].y);
            const float gl = i < glow.size() ? glow[i] : 0.f;
            const auto col = Neon::accentAt (m.pts[i].x);
            const float r = 4.5f + 2.f * gl;

            g.setColour (col.withAlpha (0.12f + 0.25f * gl));
            g.fillEllipse (c.x - r * 2.2f, c.y - r * 2.2f, r * 4.4f, r * 4.4f);
            g.setColour (Neon::bg);
            g.fillEllipse (c.x - r, c.y - r, r * 2.f, r * 2.f);
            g.setColour (col.interpolatedWith (Colours::white, 0.3f * gl));
            g.drawEllipse (c.x - r, c.y - r, r * 2.f, r * 2.f, 2.f);
        }
    }

    // Playhead
    {
        const float pos = proc.playheadPos.load (std::memory_order_relaxed);
        const float px = pl.getX() + pos * pl.getWidth();

        g.setColour (Neon::cyan.withAlpha (0.10f));
        g.fillRect (Rectangle<float> (px - 6.f, pl.getY(), 12.f, pl.getHeight()));
        g.setColour (Neon::cyan.withAlpha (0.25f));
        g.fillRect (Rectangle<float> (px - 2.5f, pl.getY(), 5.f, pl.getHeight()));
        g.setColour (Colour (0xffd8fbff));
        g.fillRect (Rectangle<float> (px - 0.8f, pl.getY(), 1.6f, pl.getHeight()));

        const auto dot = toPx (pos, m.evaluate (pos, gt));
        g.setColour (Neon::cyan.withAlpha (0.3f));
        g.fillEllipse (dot.x - 9.f, dot.y - 9.f, 18.f, 18.f);
        g.setColour (Colours::white);
        g.fillEllipse (dot.x - 3.5f, dot.y - 3.5f, 7.f, 7.f);

        // aktueller Gain
        g.setFont (Neon::font (11.f, true));
        g.setColour (Neon::text.withAlpha (0.85f));
        g.drawText (String (roundToInt (proc.gainDisplay.load (std::memory_order_relaxed) * 100.f)) + " %",
                    Rectangle<float> (pl.getRight() - 60.f, pl.getY() + 2.f, 56.f, 14.f), Justification::right);
    }

    // Freihand-Vorschau
    if (drawing && stroke.size() > 1)
    {
        Path sp;
        for (size_t i = 0; i < stroke.size(); ++i)
        {
            const auto p = toPx (stroke[i].x, stroke[i].y);
            if (i == 0) sp.startNewSubPath (p); else sp.lineTo (p);
        }
        g.setColour (Neon::violet.withAlpha (0.35f));
        g.strokePath (sp, PathStrokeType (7.f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Colours::white.withAlpha (0.9f));
        g.strokePath (sp, PathStrokeType (2.f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    if (drawMode)
    {
        g.setFont (Neon::font (11.f, true));
        g.setColour (Neon::violet);
        g.drawText ("DRAW", Rectangle<float> (pl.getX() + 48.f, pl.getY() + 2.f, 60.f, 12.f), Justification::left);
    }
}
