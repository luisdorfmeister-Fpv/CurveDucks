#include "CurveModel.h"
#include <algorithm>
#include <cmath>

void CurveModel::setDefault()
{
    pts = { { 0.f, 0.f, -0.35f }, { 0.55f, 1.f, 0.f }, { 1.f, 1.f, 0.f } };
}

float CurveModel::shape (float u, float t) noexcept
{
    u = juce::jlimit (0.f, 1.f, u);
    if (std::abs (t) < 1.0e-4f)
        return u;

    const float k = std::pow (8.f, std::abs (t));
    return t > 0.f ? std::pow (u, k)                  // langsamer Start, steiles Ende
                   : 1.f - std::pow (1.f - u, k);     // schneller Start, flaches Ende
}

float CurveModel::segmentValue (size_t s, float x, float gt) const noexcept
{
    const auto& a = pts[s];
    const auto& b = pts[s + 1];
    const float dx = b.x - a.x;
    const float u  = dx > 1.0e-6f ? (x - a.x) / dx : 1.f;
    const float t  = juce::jlimit (-1.f, 1.f, a.tension + gt);
    return a.y + (b.y - a.y) * shape (u, t);
}

float CurveModel::evaluate (float x, float gt) const noexcept
{
    if (pts.size() < 2)
        return pts.empty() ? 1.f : pts[0].y;

    x = juce::jlimit (0.f, 1.f, x);
    size_t i = 0;
    while (i + 2 < pts.size() && x > pts[i + 1].x)
        ++i;

    return juce::jlimit (0.f, 1.f, segmentValue (i, x, gt));
}

void CurveModel::renderLUT (float* dst, int n, float gt) const noexcept
{
    if (pts.size() < 2)
    {
        for (int i = 0; i < n; ++i)
            dst[i] = 1.f;
        return;
    }

    size_t seg = 0;
    for (int i = 0; i < n; ++i)
    {
        const float x = (float) i / (float) n;
        while (seg + 2 < pts.size() && x > pts[seg + 1].x)
            ++seg;
        dst[i] = juce::jlimit (0.f, 1.f, segmentValue (seg, x, gt));
    }
}

int CurveModel::insertPoint (float x, float y)
{
    if ((int) pts.size() >= kMaxPoints)
        return -1;

    x = juce::jlimit (0.f, 1.f, x);
    y = juce::jlimit (0.f, 1.f, y);

    size_t idx = 0;
    while (idx < pts.size() && pts[idx].x <= x)
        ++idx;

    if (idx == 0 || idx >= pts.size())
        return -1;

    if (x - pts[idx - 1].x < 0.003f || pts[idx].x - x < 0.003f)
        return -1;

    // neuer Punkt übernimmt die Krümmung des geteilten Segments (Form bleibt ähnlich)
    pts.insert (pts.begin() + (std::ptrdiff_t) idx, { x, y, pts[idx - 1].tension });
    return (int) idx;
}

void CurveModel::removePoint (int index)
{
    if (index > 0 && index < (int) pts.size() - 1)
        pts.erase (pts.begin() + index);
}

void CurveModel::mirror()
{
    const size_t n = pts.size();
    if (n < 2)
        return;

    std::vector<CurvePoint> out (n);
    for (size_t i = 0; i < n; ++i)
    {
        const auto& src = pts[n - 1 - i];
        out[i].x = 1.f - src.x;
        out[i].y = src.y;
        // Segment (i -> i+1) entspricht dem alten Segment (n-2-i -> n-1-i), rückwärts gelesen
        out[i].tension = (i + 1 < n) ? -pts[n - 2 - i].tension : 0.f;
    }
    pts = std::move (out);
    sanitise();
}

void CurveModel::invert()
{
    for (auto& p : pts)
        p.y = 1.f - p.y;
}

void CurveModel::sanitise()
{
    if (pts.size() < 2)
    {
        setDefault();
        return;
    }

    std::stable_sort (pts.begin(), pts.end(), [] (const CurvePoint& a, const CurvePoint& b) { return a.x < b.x; });

    for (auto& p : pts)
    {
        p.x = juce::jlimit (0.f, 1.f, p.x);
        p.y = juce::jlimit (0.f, 1.f, p.y);
        p.tension = juce::jlimit (-1.f, 1.f, p.tension);
    }

    pts.front().x = 0.f;
    pts.back().x  = 1.f;

    std::vector<CurvePoint> out;
    out.push_back (pts.front());

    for (size_t i = 1; i < pts.size(); ++i)
    {
        const bool isLast = (i == pts.size() - 1);

        if (pts[i].x - out.back().x >= 0.001f)
            out.push_back (pts[i]);
        else if (isLast)
        {
            if (out.size() > 1)
                out.back() = pts[i];
            else
                out.push_back (pts[i]);
        }
    }

    pts = std::move (out);
    if (pts.size() < 2)
        setDefault();
}

//==============================================================================
static void rdp (const std::vector<float>& y, int i0, int i1, int R, float eps, std::vector<int>& keep)
{
    if (i1 <= i0 + 1)
        return;

    const float x0 = (float) i0 / (float) R, y0 = y[(size_t) i0];
    const float x1 = (float) i1 / (float) R, y1 = y[(size_t) i1];
    const float len = std::sqrt ((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));

    float maxD = 0.f;
    int maxI = -1;

    for (int i = i0 + 1; i < i1; ++i)
    {
        const float x = (float) i / (float) R;
        const float d = len > 1.0e-9f
                            ? std::abs ((y1 - y0) * (x - x0) - (x1 - x0) * (y[(size_t) i] - y0)) / len
                            : std::abs (y[(size_t) i] - y0);
        if (d > maxD)
        {
            maxD = d;
            maxI = i;
        }
    }

    if (maxI >= 0 && maxD > eps)
    {
        keep.push_back (maxI);
        rdp (y, i0, maxI, R, eps, keep);
        rdp (y, maxI, i1, R, eps, keep);
    }
}

void CurveModel::applyFreehand (const std::vector<juce::Point<float>>& stroke)
{
    if (stroke.size() < 2)
        return;

    constexpr int R = 512;
    std::vector<float> fy ((size_t) R + 1, -1.f);

    float xmin = 1.f, xmax = 0.f;
    for (auto& p : stroke)
    {
        xmin = std::min (xmin, p.x);
        xmax = std::max (xmax, p.x);
    }

    if (xmax - xmin < 0.01f)
        return;

    // Strich als Funktion y(x) abtasten (später gezeichnet überschreibt früher gezeichnet)
    for (size_t k = 0; k + 1 < stroke.size(); ++k)
    {
        auto a = stroke[k], b = stroke[k + 1];
        if (a.x > b.x)
            std::swap (a, b);

        const int i0 = juce::jlimit (0, R, juce::roundToInt (a.x * R));
        const int i1 = juce::jlimit (0, R, juce::roundToInt (b.x * R));

        for (int i = i0; i <= i1; ++i)
        {
            const float u = i1 > i0 ? (float) (i - i0) / (float) (i1 - i0) : 0.f;
            fy[(size_t) i] = a.y + (b.y - a.y) * u;
        }
    }

    const int lo = juce::jlimit (0, R, juce::roundToInt (xmin * R));
    const int hi = juce::jlimit (0, R, juce::roundToInt (xmax * R));
    if (hi - lo < 2)
        return;

    // Lücken füllen
    int last = -1;
    for (int i = lo; i <= hi; ++i)
    {
        if (fy[(size_t) i] >= 0.f)
        {
            if (last >= 0 && i - last > 1)
                for (int j = last + 1; j < i; ++j)
                    fy[(size_t) j] = fy[(size_t) last] + (fy[(size_t) i] - fy[(size_t) last]) * (float) (j - last) / (float) (i - last);
            last = i;
        }
    }

    // Glätten (gleitender Mittelwert, 3 Durchgänge)
    for (int pass = 0; pass < 3; ++pass)
    {
        auto tmp = fy;
        for (int i = lo + 1; i < hi; ++i)
        {
            const int a = std::max (lo, i - 2), b = std::min (hi, i + 2);
            float sum = 0.f;
            for (int j = a; j <= b; ++j)
                sum += tmp[(size_t) j];
            fy[(size_t) i] = sum / (float) (b - a + 1);
        }
    }

    for (int i = lo; i <= hi; ++i)
        fy[(size_t) i] = juce::jlimit (0.f, 1.f, fy[(size_t) i]);

    // Zu Punkten vereinfachen
    std::vector<int> keep { lo, hi };
    rdp (fy, lo, hi, R, 0.012f, keep);
    std::sort (keep.begin(), keep.end());

    const float xl = (float) lo / (float) R, xr = (float) hi / (float) R;
    std::vector<CurvePoint> res;

    for (auto& p : pts)
        if (p.x < xl - 0.004f)
            res.push_back (p);

    for (int idx : keep)
        res.push_back ({ (float) idx / (float) R, fy[(size_t) idx], 0.f });

    for (auto& p : pts)
        if (p.x > xr + 0.004f)
            res.push_back (p);

    if (res.front().x > 0.002f)
        res.insert (res.begin(), { 0.f, res.front().y, 0.f });
    if (res.back().x < 0.998f)
        res.push_back ({ 1.f, res.back().y, 0.f });

    if ((int) res.size() > kMaxPoints)
        return;

    pts = std::move (res);
    sanitise();
}

//==============================================================================
juce::String CurveModel::toString() const
{
    juce::StringArray parts;
    for (auto& p : pts)
        parts.add (juce::String (p.x, 5) + "," + juce::String (p.y, 5) + "," + juce::String (p.tension, 4));
    return parts.joinIntoString (";");
}

bool CurveModel::fromString (const juce::String& s)
{
    juce::StringArray toks;
    toks.addTokens (s, ";", "");
    toks.removeEmptyStrings();

    std::vector<CurvePoint> parsed;
    for (auto& t : toks)
    {
        juce::StringArray c;
        c.addTokens (t, ",", "");
        if (c.size() < 3)
            continue;
        parsed.push_back ({ c[0].getFloatValue(), c[1].getFloatValue(), c[2].getFloatValue() });
    }

    if (parsed.size() < 2 || (int) parsed.size() > kMaxPoints)
        return false;

    pts = std::move (parsed);
    sanitise();
    return true;
}

juce::Path CurveModel::toPath (juce::Rectangle<float> area, float gt, float stepPx) const
{
    juce::Path p;
    const int n = juce::jmax (2, (int) (area.getWidth() / juce::jmax (0.5f, stepPx)));

    for (int i = 0; i <= n; ++i)
    {
        const float x  = (float) i / (float) n;
        const float px = area.getX() + x * area.getWidth();
        const float py = area.getBottom() - evaluate (x, gt) * area.getHeight();
        if (i == 0)
            p.startNewSubPath (px, py);
        else
            p.lineTo (px, py);
    }
    return p;
}
