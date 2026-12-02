/*
 * SPDX-License-Identifier: GPL-3.0-only
 * Jubelle engine (je::layout). Not part of MuseScore.
 *
 * Ported from MuseScore's AccidentalsLayout (rendering/score/accidentalslayout.cpp), ChordLayout::updateLedgerLines
 * (rendering/score/chordlayout.cpp), the accidental part of TLayout::layoutAccidental and the padding table's
 * accidental values (rendering/paddingtable.cpp) (GPL-3.0). The steps and their names follow MuseScore's.
 */
#include <cstdio>
#include <cstdlib>
#include "accidentals.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>

#include "model/fields.h"
#include "model/fragment.h"
#include "shape.h"

namespace je::layout {
namespace F = model::fields;
using model::Object;

namespace {
enum class AccType { Flat, Flat2, Natural, Sharp, Sharp2, Other };

AccType accTypeOf(SymId s)
{
    switch (s) {
    case SymId::accidentalFlat: return AccType::Flat;
    case SymId::accidentalDoubleFlat: return AccType::Flat2;
    case SymId::accidentalNatural: return AccType::Natural;
    case SymId::accidentalSharp: return AccType::Sharp;
    case SymId::accidentalDoubleSharp: return AccType::Sharp2;
    default: return AccType::Other;
    }
}

std::string valueOf(const Object* o, const std::string& tag)
{
    if (!o) {
        return std::string();
    }
    std::string v = model::fragment::value(o->text(F::DETAILS), tag);
    return v.empty() ? model::fragment::value(o->text(F::DETAILS_AFTER), tag) : v;
}

struct Acc {
    NoteLayout* note = nullptr;
    ChordLayout* chord = nullptr;
    SymId sym = SymId::noSym;
    AccType type = AccType::Other;
    int line = 0;
    double mag = 1.0;
    int stackingOffset = 0;   // the user's stacking order offset
    Shape shape;              // at the accidental's own place (MuseScore's acc->shape())
    Rect bbox;
    double noteX = 0.0, noteY = 0.0, chordX = 0.0;   // in the score's spaces
    double x = 0.0;           // its pos x, from its note
    int column = 0;
    int verticalSubgroup = 0;
    int stackingNumber = 0;
    std::vector<Acc*> octaves, seconds;
    int stackingOrder() const { return stackingNumber + stackingOffset; }
};

using Group = std::vector<Acc*>;
using Groups = std::vector<Group>;

//! muse::VectorView: a window onto a vector that shrinks from either end
struct View {
    std::vector<Acc*>& v;
    size_t b, e;
    explicit View(std::vector<Acc*>& vec)
        : v(vec), b(0), e(vec.size()) {}
    bool empty() const { return b == e; }
    Acc* pop_front() { return v[b++]; }
    Acc* pop_back() { return v[--e]; }
    bool remove(Acc* a)
    {
        auto end = std::remove(v.begin() + std::ptrdiff_t(b), v.begin() + std::ptrdiff_t(e), a);
        const size_t ne = size_t(end - v.begin());
        const bool changed = ne != e;
        e = ne;
        return changed;
    }
    template<class P>
    bool remove_if(P&& pred)
    {
        auto end = std::remove_if(v.begin() + std::ptrdiff_t(b), v.begin() + std::ptrdiff_t(e), pred);
        const size_t ne = size_t(end - v.begin());
        const bool changed = ne != e;
        e = ne;
        return changed;
    }
    template<class P>
    bool reverse_remove_if(P&& pred)
    {
        auto rb = std::make_reverse_iterator(v.begin() + std::ptrdiff_t(e));
        auto re = std::make_reverse_iterator(v.begin() + std::ptrdiff_t(b));
        auto nb = std::remove_if(rb, re, pred).base();
        const size_t nbI = size_t(nb - v.begin());
        const bool changed = nbI != b;
        b = nbI;
        return changed;
    }
};

struct Context {
    std::vector<Acc*> all;
    std::vector<ChordLayout*> chords;
    Shape chordsShape;
    Shape stackedShape;
    std::vector<Acc*> stacked;
    Groups subChords;
    size_t subChordsBeforeOctaveMerge = 0;
    double sp = 1.0;
    double accidentalDistance = 0.0;
    bool followNoteDisplacement = false, alignOctavesAcross = false, keepSecondsTogether = false, alignOffsetOctaves = false;
    // MuseScore's hardcoded values, in spaces
    double vAccAcc() const { return 0.15 * sp; }
    double vSharpSharp() const { return 0.05 * sp; }
    double vAccChord() const { return 0.10 * sp; }
    double padVerticals() const { return 0.1 * sp; }
    double xSplit() const { return 0.5 * sp; }
    double xAlign() const { return 0.75 * sp; }
    // MuseScore rounds some positions to its raster units (1/1200 inch); one spatium is this many of them
    double raster = 1.0;
    double rounded(double x) const { return std::round(x * raster) / raster; }
    double sharpNaturalLedger() const { return 0.1 * sp; }
    double reducedFlatToNote() const { return 0.15 * sp; }
    double flatKerningOfFourth() const { return -0.15 * sp; }
    double naturalKerningOfFourth() const { return -0.05 * sp; }
    static constexpr size_t smallGroupLimit = 3;
    static constexpr size_t largeGroupLimit = 6;
};

void sortTopDown(Group& g)
{
    std::sort(g.begin(), g.end(), [](const Acc* a, const Acc* b) {
        if (a->line == b->line) {
            return a->noteX + a->chordX > b->noteX + b->chordX;
        }
        return a->line < b->line;
    });
}

bool isOctave(const Acc* a, const Acc* b)
{
    return a->sym == b->sym && std::abs(b->line - a->line) % 7 == 0;   // the same accidental type
}

double xRelativeToSegment(const Acc* a)
{
    return a->x + a->noteX + a->chordX;
}

void setXRelativeToSegment(Acc* a, double x)
{
    a->x = x - a->noteX - a->chordX;
}

struct Placement {
    const style::Style& st;
    Context& ctx;
    // the padding table's accidental values (paddingtable.cpp)
    double padNote, padLedger, padStem;

    Placement(const style::Style& s, Context& c)
        : st(s), ctx(c)
    {
        padNote = st.value(Sid::accidentalNoteDistance);
        padLedger = 0.18 * c.sp;
        padStem = padNote;
    }

    double computePadding(const Acc* acc, const ShapeElement& el) const
    {
        const bool isFlat = acc->type == AccType::Flat || acc->type == AccType::Flat2;
        if (isFlat && el.kind == ShapeKind::LedgerLine && el.itemY > acc->noteY) {
            return 0.0;
        }
        if (acc->type == AccType::Sharp && el.kind == ShapeKind::LedgerLine && el.itemY > acc->noteY + 1.1 * ctx.sp) {
            return 0.0;
        }
        if (isFlat && el.kind == ShapeKind::Note && el.itemY > acc->noteY) {
            return ctx.reducedFlatToNote();
        }
        const double pad = el.kind == ShapeKind::Note ? padNote : el.kind == ShapeKind::LedgerLine ? padLedger
                           : el.kind == ShapeKind::Stem ? padStem : 0.1 * ctx.sp;
        return pad * 0.5 * (acc->mag + el.mag);
    }

    double additionalPaddingForVerticals(const Acc* acc, const ShapeElement& el, const Acc* other) const
    {
        if (acc->type != AccType::Natural || (el.kind != ShapeKind::Accidental && el.kind != ShapeKind::Stem)) {
            return 0.0;
        }
        if (el.kind == ShapeKind::Accidental && other) {
            if (other->type != AccType::Natural && other->type != AccType::Flat && other->type != AccType::Flat2) {
                return 0.0;
            }
            const int lineDiff = other->line - acc->line;
            if (lineDiff < -2 || lineDiff > 5) {
                return 0.0;
            }
        }
        return ctx.padVerticals();
    }

    double kerningIntoChord(const Acc* acc, const Shape& accShape, const ShapeElement& el) const
    {
        if (el.kind == ShapeKind::LedgerLine && (acc->type == AccType::Natural || acc->type == AccType::Sharp)) {
            if (el.itemY > accShape.top() && el.itemY < accShape.bottom()) {
                return accShape.right() - el.l + ctx.sharpNaturalLedger();
            }
        }
        return 0.0;
    }

    double minToChord(const Acc* acc, const Shape& accShape) const
    {
        double dist = -DBL_MAX;
        for (const ShapeElement& a : accShape.elements()) {
            for (const ShapeElement& c : ctx.chordsShape.elements()) {
                if (intersects(a.t, a.b, c.t, c.b, ctx.vAccChord())) {
                    double padding = computePadding(acc, c);
                    padding += additionalPaddingForVerticals(acc, c, nullptr);
                    dist = std::max(dist, a.r - c.l + padding);
                }
                dist = std::max(dist, kerningIntoChord(acc, accShape, c));
            }
        }
        return dist;
    }

    static bool exceptionOfFourth(const Acc* a, const Acc* b)
    {
        if (!a || !b) {
            return false;
        }
        return (a->type == AccType::Flat || a->type == AccType::Flat2)
               && (b->type == AccType::Flat || b->type == AccType::Flat2 || b->type == AccType::Natural) && a->line - b->line == 3;
    }
    static bool exceptionOfNaturalsSixth(const Acc* a, const Acc* b)
    {
        return a->type == AccType::Natural && b->type == AccType::Natural && std::abs(b->line - a->line) == 5;
    }
    double verticalPadding(const Acc* a, const Acc* b) const
    {
        const double v = a->type == AccType::Sharp && b->type == AccType::Sharp ? ctx.vSharpSharp() : ctx.vAccAcc();
        return v * 0.5 * (a->mag + b->mag);
    }
    double horizontalPadding(const Acc* a, const Acc* b) const { return ctx.accidentalDistance * 0.5 * (a->mag + b->mag); }

    bool canFitInSameColumn(const Acc* a, const Acc* b) const
    {
        if (exceptionOfNaturalsSixth(a, b)) {
            return true;
        }
        const Rect ra = a->bbox.translated(0.0, a->noteY), rb = b->bbox.translated(0.0, b->noteY);
        return !intersects(ra.t, ra.b, rb.t, rb.b, verticalPadding(a, b));
    }

    double minToGroup(Acc* acc, Shape accShape, const Shape& group) const
    {
        double dist = 0.0;
        int column = acc->column;
        bool collision;
        int iter = 0;
        do {
            ++iter;
            double cur = 0.0;
            collision = false;
            for (const ShapeElement& g : group.elements()) {
                const Acc* acc2 = g.item >= 0 ? ctx.all[size_t(g.item)] : nullptr;
                if (exceptionOfFourth(acc, acc2)) {
                    const double d = accShape.right() - g.l + (acc2->type == AccType::Natural ? ctx.naturalKerningOfFourth() : ctx.flatKerningOfFourth());
                    if (std::abs(d) > 1e-9 && d > cur) {
                        collision = true;
                        cur = d;
                    }
                    column = std::max(column, acc2->column + 1);
                    continue;
                }
                const double vp = verticalPadding(acc, acc2);
                const double hp = horizontalPadding(acc, acc2);
                const double tol = 0.999 * hp;
                if (accShape.intersects(g.adjusted(-tol, -vp, tol, vp))) {
                    collision = true;
                } else {
                    continue;
                }
                if (!exceptionOfNaturalsSixth(acc, acc2)) {
                    column = std::max(column, acc2->column + 1);
                }
                for (const ShapeElement& a : accShape.elements()) {
                    if (intersects(a.t, a.b, g.t, g.b, vp)) {
                        double m = a.r - g.l + hp;
                        m += additionalPaddingForVerticals(acc, g, acc2);
                        cur = std::max(cur, m);
                    }
                }
            }
            accShape.translateX(-cur);
            dist += cur;
        } while (collision && iter < 50);
        acc->column = column;
        return dist;
    }

    void checkZeroColumn(Acc* acc) const
    {
        int column = acc->column;
        if (column != 0) {
            return;
        }
        const Rect mine = acc->bbox.translated(xRelativeToSegment(acc), 0.0);
        for (Acc* s : ctx.stacked) {
            const Rect placed = s->bbox.translated(xRelativeToSegment(s), 0.0);
            if (mine.r < placed.l) {
                column = std::max(column, s->column + 1);
            }
        }
        acc->column = column;
    }

    void stack(Acc* acc)
    {
        Shape accShape = acc->shape;
        accShape.translateY(acc->noteY);
        double x = minToChord(acc, accShape);
        accShape.translateX(-x);
        const double toGroup = minToGroup(acc, accShape, ctx.stackedShape);
        accShape.translateX(-toGroup);
        x += toGroup;
        setXRelativeToSegment(acc, -x);
        checkZeroColumn(acc);
        ctx.stackedShape.add(accShape);
        ctx.stacked.push_back(acc);
    }

    // ---- ordering
    Groups groupByXPos(Group& accs) const
    {
        std::map<double, Group> equalX;
        for (Acc* acc : accs) {
            Shape rough;
            ShapeElement e;
            static_cast<Rect&>(e) = acc->bbox.translated(0.0, acc->noteY);
            e.kind = ShapeKind::Accidental;
            e.mag = acc->mag;
            rough.add(e);
            const double x = -minToChord(acc, rough) + acc->bbox.width();
            equalX[ctx.rounded(x)].push_back(acc);
        }
        double split = DBL_MAX;
        double prev = equalX.begin()->first;
        for (auto& [x, g] : equalX) {
            if (x - prev > ctx.xSplit()) {
                split = x;
                break;
            }
            prev = x;
        }
        Groups out(2);
        for (auto& [x, g] : equalX) {
            for (Acc* acc : g) {
                const int i = x >= split ? 0 : 1;
                out[size_t(i)].push_back(acc);
                acc->verticalSubgroup = i;
            }
        }
        return out;
    }

    static void moveOctavesToSecondGroup(Groups& groups)
    {
        Group& first = groups[0];
        Group& second = groups[1];
        auto it = first.begin();
        while (it != first.end()) {
            Acc* acc = *it;
            bool moved = false;
            for (Acc* o : acc->octaves) {
                if (std::find(second.begin(), second.end(), o) != second.end()) {
                    moved = true;
                    second.push_back(acc);
                    acc->verticalSubgroup = 1;
                    break;
                }
            }
            it = moved ? first.erase(it) : it + 1;
        }
    }

    Groups splitByAccidDisplacement(Group& accs) const
    {
        Groups groups = groupByXPos(accs);
        groups.erase(std::remove_if(groups.begin(), groups.end(), [](const Group& g) { return g.empty(); }), groups.end());
        if (groups.size() > 1 && groups[0].size() > 1) {
            moveOctavesToSecondGroup(groups);
        }
        for (Group& g : groups) {
            sortTopDown(g);
        }
        return groups;
    }

    static void moveSecondsInSameGroup(Groups& groups)
    {
        bool moved;
        do {
            moved = false;
            for (size_t i = 0; i + 1 < groups.size(); ++i) {
                Group& g = groups[i];
                Group& next = groups[i + 1];
                for (size_t j = 0; j < g.size(); ++j) {
                    Acc* a1 = g[j];
                    for (Acc* s : a1->seconds) {
                        auto f = std::find(next.begin(), next.end(), s);
                        if (f != next.end()) {
                            next.erase(f);
                            moved = true;
                            auto pos = g.begin() + std::ptrdiff_t(j);
                            if (s->line < a1->line) {
                                g.insert(pos, s);
                            } else {
                                g.insert(pos + 1, s);
                            }
                            break;
                        }
                    }
                    if (moved) {
                        break;
                    }
                }
                if (next.empty()) {
                    groups.erase(groups.begin() + std::ptrdiff_t(i + 1));
                }
                if (moved) {
                    break;
                }
            }
        } while (moved);
    }

    Groups splitByNoteDisplacement(Group& accs) const
    {
        std::map<double, Group> equalNoteX;
        for (Acc* acc : accs) {
            equalNoteX[ctx.rounded(acc->noteX + acc->chordX)].push_back(acc);
        }
        Groups groups;
        for (auto it = equalNoteX.rbegin(); it != equalNoteX.rend(); ++it) {
            groups.push_back(it->second);
        }
        if (ctx.keepSecondsTogether) {
            moveSecondsInSameGroup(groups);
        }
        for (size_t i = 0; i < groups.size(); ++i) {
            for (Acc* acc : groups[i]) {
                acc->verticalSubgroup = int(i);
            }
        }
        return groups;
    }

    void mergeSubGroupsWithOctavesAcross()
    {
        auto across = [](const Group& a, const Group& b) {
            for (const Acc* x : a) {
                for (Acc* o : x->octaves) {
                    if (std::find(b.begin(), b.end(), o) != b.end()) {
                        return true;
                    }
                }
            }
            return false;
        };
        bool found;
        do {
            found = false;
            for (size_t i = 0; i + 1 < ctx.subChords.size() && !found; ++i) {
                for (size_t j = i + 1; j < ctx.subChords.size(); ++j) {
                    if (across(ctx.subChords[i], ctx.subChords[j])) {
                        found = true;
                        ctx.subChords[i].insert(ctx.subChords[i].end(), ctx.subChords[j].begin(), ctx.subChords[j].end());
                        ctx.subChords.erase(ctx.subChords.begin() + std::ptrdiff_t(j));
                        break;
                    }
                }
            }
        } while (found);
    }

    Groups splitIntoPriorityGroups(Group& accs)
    {
        Groups groups;
        if (ctx.followNoteDisplacement) {
            for (Group& g : splitByNoteDisplacement(accs)) {
                Groups sub = splitByAccidDisplacement(g);
                groups.insert(groups.end(), sub.begin(), sub.end());
            }
        } else {
            groups = splitByAccidDisplacement(accs);
        }
        const size_t count = groups.size();
        if (ctx.alignOctavesAcross) {
            mergeSubGroupsWithOctavesAcross();   // (on the sub-chords, as MuseScore does here)
            if (groups.size() != count) {
                for (Group& g : groups) {
                    sortTopDown(g);
                }
            }
        }
        return groups;
    }

    void findAndInsertSecond(Acc* acc, Group& placed, View& toPlace) const
    {
        for (Acc* s : acc->seconds) {
            if (toPlace.remove(s)) {
                if (ctx.followNoteDisplacement && s->noteX > acc->noteX) {
                    placed.insert(std::find(placed.begin(), placed.end(), acc), s);
                } else {
                    placed.push_back(s);
                }
            }
        }
    }

    bool findAndInsertOctave(Acc* acc, Group& placed, View& toPlace, bool acceptAbove = true, bool acceptBelow = true) const
    {
        bool found = false;
        const int thisLine = acc->line;
        for (Acc* o : acc->octaves) {
            const bool removed = toPlace.remove_if([&](Acc* a) {
                if (a == o) {
                    const bool accept = (o->line < thisLine && acceptAbove) || (o->line > thisLine && acceptBelow);
                    if (accept) {
                        found = true;
                        return true;
                    }
                }
                return false;
            });
            if (removed) {
                placed.push_back(o);
                if (ctx.keepSecondsTogether) {
                    findAndInsertSecond(o, placed, toPlace);
                }
            }
        }
        return found;
    }

    void standardOrdering(Group& accs) const
    {
        Group placed;
        View toPlace(accs);
        bool fromTop = true;
        while (!toPlace.empty()) {
            Acc* acc = fromTop ? toPlace.pop_front() : toPlace.pop_back();
            placed.push_back(acc);
            if (ctx.keepSecondsTogether) {
                findAndInsertSecond(acc, placed, toPlace);
            }
            fromTop = findAndInsertOctave(acc, placed, toPlace) ? true : !fromTop;
        }
        accs = placed;
    }

    void compactOrdering(Group& accs) const
    {
        const size_t total = accs.size();
        Acc* const bottomAcc = accs.back();
        Group placed;
        View toPlace(accs);
        bool fromTop = true;
        while (!toPlace.empty()) {
            Acc* acc = fromTop ? toPlace.pop_front() : toPlace.pop_back();
            placed.push_back(acc);
            bool fits = false, hitBottom = false;
            if (findAndInsertOctave(acc, placed, toPlace, !fromTop, fromTop)) {
                fits = true;
                acc = placed.back();
                hitBottom = acc == bottomAcc;
            }
            auto pred = [&](Acc* a2) {
                if ((fromTop && a2->line < acc->line) || (!fromTop && a2->line > acc->line)) {
                    return false;
                }
                if (canFitInSameColumn(acc, a2)) {
                    if (!a2->octaves.empty()) {
                        return false;
                    }
                    fits = true;
                    placed.push_back(a2);
                    acc = a2;
                    if (a2 == bottomAcc) {
                        hitBottom = true;
                    }
                    return true;
                }
                return false;
            };
            if (fromTop) {
                toPlace.remove_if(pred);
            } else {
                toPlace.reverse_remove_if(pred);
            }
            if (ctx.keepSecondsTogether) {
                for (size_t i = 0; i < placed.size(); ++i) {
                    findAndInsertSecond(placed[i], placed, toPlace);
                }
            }
            fromTop = (hitBottom || (fits && total <= Context::largeGroupLimit)) ? true : !fromTop;
        }
        accs = placed;
    }

    void leastColumnsOrdering(Group& accs) const
    {
        Group standard = accs, compact = accs;
        standardOrdering(standard);
        compactOrdering(compact);
        auto columns = [&](Group& g) {
            std::map<Acc*, int> col;
            col[g.front()] = 0;
            int maxColumn = 0;
            for (size_t i = 1; i < g.size(); ++i) {
                Acc* a1 = g[i];
                col[a1] = maxColumn;
                for (int j = int(i) - 1; j >= 0; --j) {
                    Acc* a2 = g[size_t(j)];
                    if (col[a2] < maxColumn) {
                        continue;
                    }
                    if (!canFitInSameColumn(a1, a2)) {
                        maxColumn += 1;
                        col[a1] = maxColumn;
                    }
                }
            }
            return maxColumn;
        };
        accs = columns(compact) < columns(standard) ? compact : standard;
    }

    void determineStackingOrder(Group& accs) const
    {
        const size_t n = accs.size();
        if (n <= Context::smallGroupLimit) {
            standardOrdering(accs);
        } else if (n > Context::largeGroupLimit || (ctx.alignOctavesAcross && ctx.subChordsBeforeOctaveMerge > 1)) {
            compactOrdering(accs);
        } else {
            leastColumnsOrdering(accs);
        }
    }

    static void applyOrderingOffsets(Group& accs)
    {
        int n = 0;
        for (Acc* a : accs) {
            a->stackingNumber = n++;
        }
        for (Acc* a : accs) {
            const int order = a->stackingOrder();
            if (order < 0) {
                a->stackingOffset -= order;
            } else if (order >= n) {
                a->stackingOffset -= order - n + 1;
            }
        }
        std::sort(accs.begin(), accs.end(), [](const Acc* a, const Acc* b) {
            return a->stackingOrder() == b->stackingOrder() ? a->stackingOffset < b->stackingOffset : a->stackingOrder() < b->stackingOrder();
        });
    }

    void layoutSubChord(Group& accs)
    {
        Groups priority = splitIntoPriorityGroups(accs);
        accs.clear();
        for (Group& g : priority) {
            determineStackingOrder(g);
            accs.insert(accs.end(), g.begin(), g.end());
        }
        applyOrderingOffsets(accs);
        for (Acc* a : accs) {
            stack(a);
        }
    }

    // ---- vertical alignment
    void alignVerticalSets(Groups& sets)
    {
        Groups columns;
        for (Group& g : ctx.subChords) {
            for (Acc* a : g) {
                while (columns.size() <= size_t(a->column)) {
                    columns.emplace_back();
                }
                columns[size_t(a->column)].push_back(a);
            }
        }
        for (Group& set : sets) {
            double x = DBL_MAX;
            for (Acc* a : set) {
                x = std::min(x, a->bbox.r + xRelativeToSegment(a));
            }
            for (Acc* a : set) {
                setXRelativeToSegment(a, x - a->bbox.r);
            }
            const size_t cur = size_t(set.front()->column);
            Shape groupShape;
            for (size_t c = 0; c < columns.size(); ++c) {
                if (c < cur) {
                    continue;
                }
                for (Acc* a : columns[c]) {
                    const double curX = xRelativeToSegment(a);
                    Shape s = a->shape.translated(curX, a->noteY);
                    if (std::find(set.begin(), set.end(), a) == set.end()) {
                        const double d = minToGroup(a, s, groupShape);
                        s.translateX(-d);
                        setXRelativeToSegment(a, curX - d);
                    }
                    groupShape.add(s);
                }
            }
        }
    }

    void verticallyAlign()
    {
        std::set<Acc*> grouped;
        std::map<Acc*, Group> sets;
        if (std::getenv("JE_ACC_DEBUG")) {
            for (Acc* a : ctx.all) {
                std::fprintf(stderr, "ACCDBG line=%d col=%d vsub=%d x=%.3f r=%.3f\n", a->line, a->column, a->verticalSubgroup, xRelativeToSegment(a), a->bbox.r);
            }
        }
        if (ctx.alignOffsetOctaves) {
            for (Group& g : ctx.subChords) {
                for (size_t i = 0; i < g.size(); ++i) {
                    Acc* a1 = g[i];
                    if (grouped.count(a1)) {
                        continue;
                    }
                    const double x1 = xRelativeToSegment(a1);
                    for (size_t j = i + 1; j < g.size(); ++j) {
                        Acc* a2 = g[j];
                        if (!isOctave(a1, a2) || grouped.count(a2)) {
                            continue;
                        }
                        if (std::abs(x1 - xRelativeToSegment(a2)) < 2.0 * ctx.sp) {
                            Group& set = sets[a1];
                            if (set.empty()) {
                                set.push_back(a1);
                            }
                            set.push_back(a2);
                            grouped.insert(a1);
                            grouped.insert(a2);
                            int maxColumn = 0;
                            for (Acc* a : set) {
                                maxColumn = std::max(maxColumn, a->column);
                            }
                            for (Acc* a : set) {
                                a->column = maxColumn;
                            }
                        }
                    }
                }
            }
        }
        for (size_t i = 0; i < ctx.all.size(); ++i) {
            Acc* a1 = ctx.all[i];
            if (grouped.count(a1)) {
                continue;
            }
            const double x1 = xRelativeToSegment(a1);
            for (size_t j = i + 1; j < ctx.all.size(); ++j) {
                Acc* a2 = ctx.all[j];
                if (a2->type != a1->type || a2->sym != a1->sym || grouped.count(a2) || a1->mag != a2->mag) {
                    continue;
                }
                if (a1->column == a2->column && a1->verticalSubgroup == a2->verticalSubgroup
                    && std::abs(x1 - xRelativeToSegment(a2)) < ctx.xAlign()) {
                    Group& set = sets[a1];
                    if (set.empty()) {
                        set.push_back(a1);
                    }
                    set.push_back(a2);
                    grouped.insert(a1);
                    grouped.insert(a2);
                }
            }
        }
        if (sets.empty()) {
            return;
        }
        // MuseScore keys this map by pointer, so by the order its accidentals were made (the score's order);
        // here the pool's order, chord by chord, bottom up
        Groups list;
        for (auto& [k, g] : sets) {
            list.push_back(g);
        }
        std::sort(list.begin(), list.end(), [](const Group& a, const Group& b) { return a.front()->column < b.front()->column; });
        alignVerticalSets(list);
    }

    void run()
    {
        // findOctavesAndSeconds
        for (Acc* a1 : ctx.all) {
            a1->octaves.clear();
            a1->seconds.clear();
            for (Acc* a2 : ctx.all) {
                if (a2 == a1) {
                    continue;
                }
                if (isOctave(a1, a2)) {
                    a1->octaves.push_back(a2);
                } else if (std::abs(a1->line - a2->line) == 1) {
                    a1->seconds.push_back(a2);
                }
            }
        }
        // splitIntoSubChords
        ctx.subChords.push_back({ ctx.all.front() });
        for (size_t i = 1; i < ctx.all.size(); ++i) {
            if (ctx.all[i]->line - ctx.all[i - 1]->line >= 6) {
                ctx.subChords.push_back({ ctx.all[i] });
            } else {
                ctx.subChords.back().push_back(ctx.all[i]);
            }
        }
        bool changed;
        do {   // mergeAdjacentSubGroupsIfTooSmall
            changed = false;
            for (size_t i = 0; i + 1 < ctx.subChords.size(); ++i) {
                Group& g = ctx.subChords[i];
                Group& next = ctx.subChords[i + 1];
                const bool small = g.size() + next.size() <= Context::smallGroupLimit;
                const bool offsetNote = next.front()->noteX > 0.5 * ctx.sp;
                if (small && !offsetNote) {
                    changed = true;
                    g.insert(g.end(), next.begin(), next.end());
                    ctx.subChords.erase(ctx.subChords.begin() + std::ptrdiff_t(i + 1));
                }
            }
        } while (changed);
        ctx.subChordsBeforeOctaveMerge = ctx.subChords.size();
        if (ctx.alignOctavesAcross) {
            mergeSubGroupsWithOctavesAcross();
        }
        for (Group& g : ctx.subChords) {
            layoutSubChord(g);
        }
        verticallyAlign();
    }
};

//! ChordLayout::updateLedgerLines, as shape elements in the chord's own place
void addLedgerLines(const ScoreContext& ctx, const ChordLayout& c, double chordX, Shape& out)
{
    const style::Style& st = ctx.style();
    const style::MusicFont& font = ctx.font();
    const double unit = style::Style::def(Sid::spatium).a;
    const StaffTypeInfo& type = ctx.staffType(c.shownStaff, c.tick);
    const double staffMag = ctx.staffMag(c.shownStaff, c.tick);
    const int lineBelow = (type.lines - 1) * 2;
    const int step = type.stepOffset;
    if (c.notes.front().line + step <= lineBelow + 1 && c.notes.back().line + step >= -1) {
        return;
    }
    const double extraLen = st.value(Sid::ledgerLineLength);
    struct L {
        int line;
        double minX, maxX;
    };
    std::vector<L> lines;
    const int n = int(c.notes.size());
    for (const bool topToBottom : { false, true }) {
        const int from = topToBottom ? n - 1 : 0;
        const int delta = topToBottom ? -1 : 1;
        std::vector<L> vec;
        double hw = 0.0, minX = DBL_MAX, maxX = DBL_MIN;
        int minLine = 0, maxLine = lineBelow;
        for (int i = from; i < n && i >= 0; i += delta) {
            const NoteLayout& note = c.notes[size_t(i)];
            int l = note.line + step;
            if ((!topToBottom && l <= lineBelow + 1) || (topToBottom && l >= -1)) {
                break;
            }
            l = l < 0 ? (l + 1) & ~1 : l & ~1;
            const Object* no = ctx.obj(note.note);
            const std::string sm = valueOf(no, "small");
            const double nm = (sm == "1" || sm == "true") ? c.mag * st.value(Sid::smallNoteMag) : c.mag;
            const SymId head = c.up ? note.headUp : note.headDown;
            const style::RectF hb = font.bbox(head, nm);
            hw = std::max(hw, hb.width() / unit);
            const double x = note.x * staffMag + hb.left() / unit;
            if (x - extraLen * nm < minX) {
                minX = x - extraLen * nm;
                for (L& d : vec) {
                    if ((l < 0 && d.line >= l) || (l > 0 && d.line <= l)) {
                        d.minX = minX;
                    }
                }
            }
            if (x + hw + extraLen * nm > maxX) {
                maxX = x + hw + extraLen * nm;
                for (L& d : vec) {
                    if ((l < 0 && d.line >= l) || (l > 0 && d.line <= l)) {
                        d.maxX = maxX;
                    }
                }
            }
            if (l < minLine) {
                for (int i1 = l; i1 < minLine; i1 += 2) {
                    vec.push_back({ i1, minX, maxX });
                }
                minLine = l;
            }
            if (l > maxLine) {
                for (int i1 = maxLine + 2; i1 <= l; i1 += 2) {
                    vec.push_back({ i1, minX, maxX });
                }
                maxLine = l;
            }
        }
        if (minLine < 0 || maxLine > lineBelow) {
            lines.insert(lines.end(), vec.begin(), vec.end());
        }
    }
    const double w2 = st.value(Sid::ledgerLineWidth) * c.mag * 0.5;
    for (const L& l : lines) {
        const double y = l.line * staffMag * type.lineDistance * 0.5;
        ShapeElement e;
        e.l = l.minX + chordX;
        e.r = l.maxX + chordX;
        e.t = y - w2;
        e.b = y + w2;
        e.kind = ShapeKind::LedgerLine;
        e.mag = c.mag;
        e.itemY = y;
        out.add(e);
    }
}
}

void layoutAccidentalPlaces(const ScoreContext& ctx, std::vector<ChordLayout>& chords)
{
    const style::Style& st = ctx.style();
    const style::MusicFont& font = ctx.font();
    const double unit = style::Style::def(Sid::spatium).a;

    auto run = [&](std::vector<ChordLayout*> list, bool grace) {
        for (ChordLayout* c : list) {
            for (NoteLayout& n : c->notes) {
                n.accKnown = false;
            }
        }
        for (ChordLayout* c : list) {
            if (!c->standard || !c->upKnown || !c->mirrorKnown || (!grace && !c->xKnown) || (c->hasStem && !c->defaultStemKnown)) {
                return;
            }
            for (const NoteLayout& n : c->notes) {
                if (!n.headKnown) {
                    return;
                }
            }
        }
        const int staff = list.front()->shownStaff;
        const double staffMag = ctx.staffMag(staff, list.front()->tick);
        const StaffTypeInfo& type = ctx.staffType(staff, list.front()->tick);
        // collectAccidentals
        std::vector<Acc> pool;
        size_t count = 0;
        for (ChordLayout* c : list) {
            for (const NoteLayout& n : c->notes) {
                count += n.accidental != SymId::noSym ? 1 : 0;
            }
        }
        if (!count) {
            return;
        }
        pool.reserve(count);
        Context cx;
        cx.sp = staffMag;
        cx.raster = st.spatium();
        cx.chords = list;
        cx.accidentalDistance = st.value(Sid::accidentalDistance);
        cx.followNoteDisplacement = st.boolean(Sid::accidentalOrderFollowsNoteDisplacement);
        cx.alignOctavesAcross = st.boolean(Sid::alignAccidentalOctavesAcrossSubChords);
        cx.keepSecondsTogether = st.boolean(Sid::keepAccidentalSecondsTogether);
        cx.alignOffsetOctaves = st.boolean(Sid::alignOffsetOctaveAccidentals);
        std::vector<Acc*> redundant, invisible;
        for (ChordLayout* c : list) {
            const double chordX = grace ? 0.0 : c->x * staffMag;
            for (NoteLayout& n : c->notes) {
                if (n.accidental == SymId::noSym) {
                    continue;
                }
                const Object* no = ctx.obj(n.note);
                const std::string acc = valueOf(no, "Accidental");
                const std::string wrapped = "<x>" + acc + "</x>";
                const std::string bracket = model::fragment::value(wrapped, "bracket");
                if ((!bracket.empty() && bracket != "0") || valueOf(no, "fixed") == "1") {
                    return;   // bracketed accidentals and fixed notes: not yet
                }
                Acc a;
                a.note = &n;
                a.chord = c;
                a.sym = n.accidental;
                a.type = accTypeOf(n.accidental);
                a.line = n.line;
                const std::string ns = valueOf(no, "small");
                const double noteMag = (ns == "1" || ns == "true") ? c->mag * st.value(Sid::smallNoteMag) : c->mag;
                const std::string as = model::fragment::value(wrapped, "small");
                a.mag = noteMag * ((as == "1" || as == "true") ? st.value(Sid::smallNoteMag) : 1.0);
                const std::string so = model::fragment::value(wrapped, "stackingOrderOffset");
                a.stackingOffset = so.empty() ? 0 : std::atoi(so.c_str());
                a.noteX = n.x * staffMag;
                a.noteY = n.y * staffMag;
                a.chordX = chordX;
                a.bbox = symBox(font, a.sym, a.mag);
                pool.push_back(a);
                Acc* p = &pool.back();
                p->shape = symShapeWithCutouts(font, p->sym, p->mag, ShapeKind::Accidental, p->mag);
                bool isRedundant = false;
                for (const Acc* o : cx.all) {
                    isRedundant = isRedundant || (o->sym == p->sym && o->line == p->line);
                }
                // EngravingItem::addToSkyline: an invisible accidental, or one with automatic placement turned off,
                // isn't stacked; it stays just left of its note
                const std::string vis = model::fragment::value(wrapped, "visible");
                const std::string autoplace = model::fragment::value(wrapped, "autoplace");
                if (isRedundant) {
                    redundant.push_back(p);
                } else if (vis == "0" || vis == "false" || autoplace == "0" || autoplace == "false") {
                    invisible.push_back(p);
                } else {
                    cx.all.push_back(p);
                }
            }
        }
        for (Acc* a : invisible) {
            a->x = -a->bbox.width() - a->noteX;
        }
        for (Acc* a : redundant) {
            a->x = 0.0;
        }
        if (!cx.all.empty()) {
            sortTopDown(cx.all);
            // createChordsShape: ledger lines, noteheads and stems where they are
            for (ChordLayout* c : list) {
                const double chordX = grace ? 0.0 : c->x * staffMag;
                addLedgerLines(ctx, *c, chordX, cx.chordsShape);
                for (NoteLayout& n : c->notes) {
                    const Object* no = ctx.obj(n.note);
                    const std::string ns = valueOf(no, "small");
                    const double nm = (ns == "1" || ns == "true") ? c->mag * st.value(Sid::smallNoteMag) : c->mag;
                    Shape s = symShapeWithCutouts(font, c->up ? n.headUp : n.headDown, nm, ShapeKind::Note, nm);
                    for (ShapeElement& e : s.elements()) {
                        e.itemY = n.y * staffMag;
                    }
                    cx.chordsShape.add(s.translate(n.x * staffMag + chordX, n.y * staffMag));
                }
                const std::string stem = valueOf(ctx.obj(c->chord), "Stem");
                if (c->hasStem && stem.find("<visible>0</visible>") == std::string::npos) {
                    // the stem's line (TLayout::layoutStem), from its note's attach point to its end, before its beam
                    const NoteLayout& start = c->up ? c->notes.front() : c->notes.back();
                    const std::string ss = valueOf(ctx.obj(start.note), "small");
                    const double sm = (ss == "1" || ss == "true") ? c->mag * st.value(Sid::smallNoteMag) : c->mag;
                    const bool upAnchor = (c->up && !start.mirror) || (!c->up && start.mirror);
                    double ax = 0.0, ay = 0.0;
                    font.anchor(c->up ? start.headUp : start.headDown, upAnchor ? style::SmuflAnchor::stemUpSE : style::SmuflAnchor::stemDownNW,
                                sm, ax, ay);
                    const double upSign = c->up ? -1.0 : 1.0;
                    const double y1 = ay / unit;
                    double y2 = upSign * c->stemLength * staffMag;
                    if (c->hook) {
                        double hx = 0.0, hy = 0.0;
                        font.anchor(c->hookSym, c->up ? style::SmuflAnchor::stemUpNW : style::SmuflAnchor::stemDownSW, c->mag, hx, hy);
                        y2 += hy / unit;
                    }
                    if (c->beamed) {
                        const std::string cs = valueOf(ctx.obj(c->chord), "small");
                        y2 -= upSign * st.value(Sid::beamWidth) * staffMag * 0.5 * ((cs == "1" || cs == "true") ? st.value(Sid::smallNoteMag) : 1.0);
                    }
                    const double lw = st.value(Sid::stemWidth) * c->mag;
                    const double lineX = upSign * lw * 0.5;
                    const double stemY = (start.line + type.stepOffset) * 0.5 * type.lineDistance * staffMag;
                    ShapeElement e;
                    e.l = c->stemX * staffMag + lineX - lw * 0.5 + chordX;
                    e.r = c->stemX * staffMag + lineX + lw * 0.5 + chordX;
                    e.t = std::min(y1, y2) + stemY;
                    e.b = std::max(y1, y2) + stemY;
                    e.kind = ShapeKind::Stem;
                    e.mag = c->mag;
                    cx.chordsShape.add(e);
                }
            }
            // the accidentals' indices, for the group shapes
            for (size_t i = 0; i < cx.all.size(); ++i) {
                for (ShapeElement& e : cx.all[i]->shape.elements()) {
                    e.item = int(i);
                }
            }
            Placement(st, cx).run();
        }
        for (Acc& a : pool) {
            a.note->accX = a.x / staffMag;
            a.note->accKnown = true;
        }
    };

    std::map<std::pair<Fraction, int>, std::vector<ChordLayout*> > segments;
    for (ChordLayout& c : chords) {
        if (c.kind == 'C') {
            segments[{ c.tick, c.shownStaff }].push_back(&c);
        } else {
            run({ &c }, true);   // a grace chord on its own
        }
    }
    for (auto& [key, list] : segments) {
        std::stable_sort(list.begin(), list.end(), [](const ChordLayout* a, const ChordLayout* b) {
            return a->staff * 4 + a->voice < b->staff * 4 + b->voice;
        });
        run(list, false);
    }
}
}
