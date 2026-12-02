/*
 * SPDX-License-Identifier: GPL-3.0-only
 * Jubelle engine (je::layout). Not part of MuseScore.
 *
 * Ported from MuseScore's Shape (infrastructure/shape.cpp) and EngravingFont::constructShapeWithCutouts
 * (internal/engravingfont.cpp) (GPL-3.0).
 */
#include "shape.h"

#include <algorithm>
#include <cfloat>

#include "style/style.h"

namespace je::layout {
Shape& Shape::translate(double dx, double dy)
{
    for (ShapeElement& e : m_elements) {
        e.l += dx;
        e.r += dx;
        e.t += dy;
        e.b += dy;
    }
    return *this;
}

Shape Shape::translated(double dx, double dy) const
{
    Shape s = *this;
    s.translate(dx, dy);
    return s;
}

double Shape::left() const
{
    double v = DBL_MAX;
    for (const ShapeElement& e : m_elements) {
        v = std::min(v, e.l);
    }
    return m_elements.empty() ? 0.0 : v;
}

double Shape::right() const
{
    double v = -DBL_MAX;
    for (const ShapeElement& e : m_elements) {
        v = std::max(v, e.r);
    }
    return m_elements.empty() ? 0.0 : v;
}

double Shape::top() const
{
    double v = DBL_MAX;
    for (const ShapeElement& e : m_elements) {
        v = std::min(v, e.t);
    }
    return m_elements.empty() ? 0.0 : v;
}

double Shape::bottom() const
{
    double v = -DBL_MAX;
    for (const ShapeElement& e : m_elements) {
        v = std::max(v, e.b);
    }
    return m_elements.empty() ? 0.0 : v;
}

bool Shape::intersects(const Rect& r) const
{
    for (const ShapeElement& e : m_elements) {
        if (e.intersects(r)) {
            return true;
        }
    }
    return false;
}

Rect symBox(const style::MusicFont& font, SymId id, double mag)
{
    const double unit = style::Style::def(Sid::spatium).a;
    const style::RectF b = font.bbox(id, mag);
    return { b.left() / unit, b.top() / unit, b.right() / unit, b.bottom() / unit };
}

Shape symShapeWithCutouts(const style::MusicFont& font, SymId id, double mag, ShapeKind kind, double elementMag, int item)
{
    const double unit = style::Style::def(Sid::spatium).a;
    auto element = [&](double x1, double y1, double x2, double y2) {
        ShapeElement e;
        e.l = std::min(x1, x2) * mag / unit;
        e.r = std::max(x1, x2) * mag / unit;
        e.t = std::min(y1, y2) * mag / unit;
        e.b = std::max(y1, y2) * mag / unit;
        e.kind = kind;
        e.mag = elementMag;
        e.item = item;
        return e;
    };
    const style::RectF box = font.bbox(id, 1.0);
    const double bottom = box.bottom(), top = box.top(), left = box.left(), right = box.right();
    double nwx, nwy, nex, ney, swx, swy, sex, sey;
    font.anchor(id, style::SmuflAnchor::cutOutNW, 1.0, nwx, nwy);
    font.anchor(id, style::SmuflAnchor::cutOutNE, 1.0, nex, ney);
    font.anchor(id, style::SmuflAnchor::cutOutSW, 1.0, swx, swy);
    font.anchor(id, style::SmuflAnchor::cutOutSE, 1.0, sex, sey);
    const bool nwNull = nwx == 0.0 && nwy == 0.0, neNull = nex == 0.0 && ney == 0.0;
    const bool swNull = swx == 0.0 && swy == 0.0, seNull = sex == 0.0 && sey == 0.0;
    Shape shape;
    if (nwNull && neNull && swNull && seNull) {
        shape.add(element(left, top, right, bottom));
        return shape;
    }
    if (nwNull) {
        nwx = left, nwy = top;
    }
    if (neNull) {
        nex = right, ney = top;
    }
    if (swNull) {
        swx = left, swy = bottom;
    }
    if (seNull) {
        sex = right, sey = bottom;
    }
    const double leftInset = std::max(nwx, swx), rightInset = std::min(nex, sex);
    const double topInset = std::max(nwy, ney), bottomInset = std::min(swy, sey);
    shape.add(element(swx, bottom, sex, topInset));   // bottom
    bool rightPlaced = false;
    if (!seNull) {
        shape.add(element(right, sey, leftInset, ney));   // right
        rightPlaced = true;
    }
    bool topPlaced = false;
    if (!rightPlaced || !neNull) {
        shape.add(element(nwx, top, nex, bottomInset));   // top
        topPlaced = true;
    }
    if (!topPlaced || !nwNull) {
        shape.add(element(left, swy, rightInset, nwy));   // left
    }
    if (leftInset > rightInset && topInset < bottomInset) {
        shape.add(element(left, bottomInset, right, topInset));   // centre, horizontal
    }
    if (leftInset < rightInset && topInset > bottomInset) {
        shape.add(element(leftInset, bottom, rightInset, top));   // centre, vertical
    }
    return shape;
}
}
