/*
 * SPDX-License-Identifier: GPL-3.0-only
 * Jubelle engine (je::layout). Not part of MuseScore.
 *
 * Shapes (S7): what an element covers, as rectangles, for placing elements against each other (MuseScore's Shape and
 * ShapeElement, infrastructure/shape.h; the glyph shapes with SMuFL cut-outs of EngravingFont::shapeWithCutouts).
 * Units are the score's spaces, y down.
 */
#pragma once

#include <vector>

#include "style/font.h"
#include "style/sid.h"

namespace je::layout {
using style::Sid;
using style::SymId;

struct Rect {
    double l = 0.0, t = 0.0, r = 0.0, b = 0.0;
    double width() const { return r - l; }
    double height() const { return b - t; }
    Rect translated(double dx, double dy) const { return { l + dx, t + dy, r + dx, b + dy }; }
    Rect adjusted(double dl, double dt, double dr, double db) const { return { l + dl, t + dt, r + dr, b + db }; }
    bool intersects(const Rect& o) const { return l < o.r && o.l < r && t < o.b && o.t < b; }
};

//! The kinds of element shapes are compared by (MuseScore's ElementType, as the padding table uses them)
enum class ShapeKind : unsigned char { Note, Stem, LedgerLine, Accidental, Other };

struct ShapeElement : Rect {
    ShapeKind kind = ShapeKind::Other;
    double mag = 1.0;    // the element's size
    double itemY = 0.0;  // the element's own y (a ledger line's, a note's)
    int item = -1;       // an index the caller gives (the accidental's)
};

class Shape
{
public:
    void add(const ShapeElement& e) { m_elements.push_back(e); }
    void add(const Shape& s) { m_elements.insert(m_elements.end(), s.m_elements.begin(), s.m_elements.end()); }
    const std::vector<ShapeElement>& elements() const { return m_elements; }
    std::vector<ShapeElement>& elements() { return m_elements; }
    bool empty() const { return m_elements.empty(); }

    Shape& translate(double dx, double dy);
    void translateX(double dx) { translate(dx, 0.0); }
    void translateY(double dy) { translate(0.0, dy); }
    Shape translated(double dx, double dy) const;

    double left() const;
    double right() const;
    double top() const;
    double bottom() const;
    bool intersects(const Rect& r) const;

private:
    std::vector<ShapeElement> m_elements;
};

//! MuseScore's intersects(a, b, c, d, clearance): whether [a, b] and [c, d] overlap with that clearance
inline bool intersects(double a, double b, double c, double d, double minClearance = 0.0)
{
    if (a == b || c == d) {
        return false;
    }
    return (b + minClearance > c) && (a < d + minClearance);
}

//! A glyph's shape at a size: its bounding box, less the corners its SMuFL cut-out anchors mark
//! (EngravingFont::constructShapeWithCutouts), in the score's spaces
Shape symShapeWithCutouts(const style::MusicFont& font, SymId id, double mag, ShapeKind kind, double elementMag, int item = -1);
//! A glyph's bounding box in the score's spaces
Rect symBox(const style::MusicFont& font, SymId id, double mag);
}
