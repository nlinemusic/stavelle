/*
 * SPDX-License-Identifier: GPL-3.0-only
 * Jubelle engine (je::layout). Not part of MuseScore.
 *
 * Where accidentals stand (S7, stage ②; MuseScore's AccidentalsLayout): the accidentals of the chords at one time on
 * one staff stacked in columns to the left of the notes, clear of the noteheads, stems and ledger lines (shapes with
 * SMuFL cut-outs, so flats and sharps tuck under noteheads and ledger lines), octaves and seconds kept together,
 * same accidentals aligned; a grace chord's on their own.
 */
#pragma once

#include <vector>

#include "context.h"
#include "notes.h"

namespace je::layout {
//! Sets each note's accidental x; after layoutDots (the chords' offsets and stems must be known)
void layoutAccidentalPlaces(const ScoreContext& ctx, std::vector<ChordLayout>& chords);
}
