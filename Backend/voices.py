"""Turns homr's MusicXML into a version where Soprano, Alto, Tenor and Bass are separate parts.

Why: the audio engine plays "channels" and a filter button turns a group of channels on or off.
homr does not say who sings what, so we work it out from where the notes are and how they move.

Layout assumed (a normal hymnal): the first staff holds Soprano and Alto, the second staff holds
Tenor and Bass. Any staves after those two (for example piano) are ignored. Each staff is split into
an UPPER voice (S or T) and a LOWER voice (A or B), reading the staff left to right:

  1. Two or more notes start together: the highest is the upper voice, the rest the lower voice.
     Two notes with the SAME pitch are a unison: the note plays in both voices.
  2. One note starts while another is still being held by one voice: the new note belongs to the
     other voice (the free one).
  3. One note starts alone and nothing is being held ("a lone note"):
       * A short run of lone notes (fewer than SOLO_MIN_NOTES in a row) is a unison: it plays in
         both voices. This is what a note in the middle of a measure, or a final chord, looks like.
       * A long run (SOLO_MIN_NOTES or more in a row) is a solo. The whole run goes to the voice
         whose previous note is closest to the run's first note. If the first note is about equally
         close to both voices (or there is no earlier note), it plays in both voices.
  4. A note that is tied from an earlier note keeps that note's voice.

Never dropping a note is the priority: when the rule cannot decide, a note plays in both voices.
split_voices() also returns a short report of every solo and every undecided run so a person can
check it against the printed score.

The original file is never changed. A score with fewer than two staves is refused with a message.
"""
import copy
import logging
import xml.etree.ElementTree as ET
from pathlib import Path

log = logging.getLogger("voices")

STEP = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
GROUP_NAMES = {"S": "Soprano", "A": "Alto", "T": "Tenor", "B": "Bass"}
SOLO_MIN_NOTES = 4        # this many lone notes in a row make a solo; fewer make a unison
CLOSE_ENOUGH = 3          # semitones: if a note is this close to both voices, we cannot tell them apart


class VoiceError(Exception):
    """The score cannot be split into S/A/T/B. The message is meant for the user."""


# ---------------------------------------------------------------- small helpers
def _midi(note):
    pitch = note.find("pitch")
    if pitch is None:
        return None
    return (12 * (int(pitch.findtext("octave")) + 1) + STEP[pitch.findtext("step")]
            + int(float(pitch.findtext("alter") or 0)))


def _is_lead(note):
    """True for notes that carry the time (not the 2nd, 3rd... note of a chord, not a cue)."""
    return note.find("chord") is None


def _staff_of(note):
    return int(note.findtext("staff") or 1)


def _staves_in_order(root):
    """[(part element, staff number), ...] top to bottom."""
    result = []
    for part in root.findall("part"):
        count = 1
        attrs = part.find("measure/attributes/staves")
        if attrs is not None and attrs.text:
            count = int(attrs.text)
        result.extend((part, staff) for staff in range(1, count + 1))
    return result


# ---------------------------------------------------------------- finding who sings what
def _staff_notes(part, staff):
    """The pitched notes of one staff as dicts, in time order, with times counted from the piece start."""
    notes = []
    offset = 0
    for measure in part.findall("measure"):
        cursor = last_onset = furthest = 0
        for el in measure:
            if el.tag == "note":
                duration = int(el.findtext("duration") or 0)
                if el.find("chord") is not None:
                    onset = last_onset
                else:
                    onset = cursor
                    last_onset = onset
                    if el.find("grace") is None:
                        cursor += duration
                furthest = max(furthest, cursor)
                if (_staff_of(el) == staff and el.find("rest") is None and el.find("cue") is None
                        and _midi(el) is not None):
                    ties = {t.get("type") for t in el.findall("tie")}
                    notes.append(dict(el=el, t=offset + onset, dur=duration, pitch=_midi(el),
                                      measure=measure.get("number"), voice=el.findtext("voice") or "1",
                                      tie_start="start" in ties, tie_stop="stop" in ties))
            elif el.tag == "backup":
                cursor -= int(el.findtext("duration") or 0)
            elif el.tag == "forward":
                cursor += int(el.findtext("duration") or 0)
                furthest = max(furthest, cursor)
        offset += furthest
    notes.sort(key=lambda n: (n["t"], -n["pitch"]))
    return notes


def _roles_for_staff(part, staff, upper_name, lower_name, report):
    """{note element: 'hi' | 'lo' | 'both'} for one staff. Adds lines to `report`."""
    notes = _staff_notes(part, staff)

    # Step 1: a timeline of "starts" (notes beginning together) and "continuations" (the later half
    # of a tied note, which is not a new note and keeps the voice of the note it continues).
    timeline = []
    pending_ties = set()                     # (voice, pitch) of tied notes still being held
    for n in notes:
        key = (n["voice"], n["pitch"])
        n["cont"] = n["tie_stop"] and key in pending_ties
        if n["cont"] and not n["tie_start"]:
            pending_ties.discard(key)
        elif n["tie_start"]:
            pending_ties.add(key)
        if n["cont"]:
            timeline.append(("cont", [n]))
        elif timeline and timeline[-1][0] == "start" and timeline[-1][1][0]["t"] == n["t"]:
            timeline[-1][1].append(n)
        else:
            timeline.append(("start", [n]))
    starts = [item[1] for item in timeline if item[0] == "start"]

    # Step 2: which starts are "lone" (one note, and nothing else is being held)? Runs of
    # consecutive lone starts decide solo versus unison, so find them before assigning anything.
    busy_until = -1
    lone = {}
    for kind, group in timeline:
        t = group[0]["t"]
        if kind == "start":
            lone[id(group)] = len(group) == 1 and busy_until <= t
        busy_until = max(busy_until, max(t + n["dur"] for n in group))
    run_info = {}                            # id(start) -> (index of the run's first start, run length)
    i = 0
    while i < len(starts):
        if lone[id(starts[i])]:
            j = i
            while j < len(starts) and lone[id(starts[j])]:
                j += 1
            for k in range(i, j):
                run_info[id(starts[k])] = (i, j - i)
            i = j
        else:
            i += 1

    # Step 3: walk the timeline and give every note a voice.
    roles = {}
    last = {"hi": None, "lo": None}          # the last pitch each voice sang
    until = {"hi": -1, "lo": -1}             # when each voice's current note ends
    open_ties = {}                           # (voice, pitch) -> role of the note being held
    run_voice = {}                           # first start of a run -> "hi" | "lo" | "both"
    solos, undecided, unisons = [], [], []
    for kind, group in timeline:
        t = group[0]["t"]
        if kind == "cont":
            n = group[0]
            role = open_ties.get((n["voice"], n["pitch"]), "both")
            roles[n["el"]] = role
            for v in (("hi", "lo") if role == "both" else (role,)):
                until[v] = max(until[v], t + n["dur"])
            if not n["tie_start"]:
                open_ties.pop((n["voice"], n["pitch"]), None)
            continue
        free = [v for v in ("hi", "lo") if until[v] <= t]
        pitches = sorted({n["pitch"] for n in group}, reverse=True)
        if id(group) in run_info:                         # a lone note, nothing held
            first_index, length = run_info[id(group)]
            if first_index not in run_voice:
                first, end = starts[first_index][0], starts[first_index + length - 1][-1]
                if length < SOLO_MIN_NOTES:
                    choice = "both"
                    unisons.append((first, end))
                else:
                    d = {v: (abs(first["pitch"] - last[v]) if last[v] is not None else None) for v in last}
                    if d["hi"] is None and d["lo"] is None:
                        choice = "both"
                    elif d["hi"] is None or d["lo"] is None:
                        known = "hi" if d["hi"] is not None else "lo"
                        choice = known if d[known] <= CLOSE_ENOUGH else "both"
                    elif abs(d["hi"] - d["lo"]) < CLOSE_ENOUGH:
                        choice = "both"
                    else:
                        choice = "hi" if d["hi"] < d["lo"] else "lo"
                    (undecided if choice == "both" else solos).append((first, end, length, choice))
                run_voice[first_index] = choice
            role_of = lambda n: run_voice[first_index]
        elif len(free) == 2:                              # two or more notes start together
            role_of = lambda n: "both" if len(pitches) == 1 else ("hi" if n["pitch"] == pitches[0] else "lo")
        elif len(free) == 1:                              # one voice is holding a note: new notes are the other's
            role_of = lambda n: free[0]
        else:                                             # both busy (rare): above the held notes = upper
            held_top = max([x for x in last.values() if x is not None] or [0])
            role_of = lambda n: "hi" if n["pitch"] > held_top else "lo"
        for n in group:
            role = role_of(n)
            roles[n["el"]] = role
            for v in (("hi", "lo") if role == "both" else (role,)):
                last[v] = n["pitch"]
                until[v] = max(until[v], t + n["dur"])
            if n["tie_start"]:
                open_ties[(n["voice"], n["pitch"])] = role

    _write_report(report, upper_name, lower_name, roles, solos, undecided, unisons)
    return roles


def _write_report(report, upper, lower, roles, solos, undecided, unisons):
    name = {"hi": upper, "lo": lower, "both": f"{upper}+{lower}"}

    def where(first, end):
        a, b = first["measure"], end["measure"]
        return f"measure {a}" if a == b else f"measures {a} to {b}"

    both = sum(1 for r in roles.values() if r == "both")
    report.append(f"{upper}/{lower} staff: {len(roles)} notes, {both} play in both voices")
    for first, end, length, voice in solos:
        report.append(f"   solo for {name[voice]}: {where(first, end)} ({length} single notes in a row)")
    for first, end, length, _voice in undecided:
        report.append(f"   could not tell which voice, played in both: {where(first, end)} ({length} single notes in a row)")
    for first, end in unisons:
        report.append(f"   short single-note stretch, treated as a unison: {where(first, end)}")


# ---------------------------------------------------------------- building the new parts
def _make_part(part, part_id, staff, keep):
    """Copy of `part` in which only the notes with keep(note) true still sound; the rest become rests."""
    new = copy.deepcopy(part)
    new.set("id", part_id)
    sounded = 0
    originals = list(part.iter("note"))
    copies = list(new.iter("note"))
    for old, note in zip(originals, copies):
        if staff is not None and _staff_of(note) != staff:
            wanted = False
        else:
            wanted = keep(old)
        if wanted and note.find("rest") is None and _midi(note) is not None:
            sounded += 1
            continue
        if note.find("rest") is not None:
            continue
        note.set("_drop", "1")                       # marked now, handled below (chords need care)
    for measure in new.findall("measure"):
        _clean_measure(measure)
    return new, sounded


def _clean_measure(measure):
    """Turn marked notes into rests, keeping every chord's timing intact."""
    children = list(measure)
    i = 0
    while i < len(children):
        el = children[i]
        if el.tag == "note" and el.find("chord") is None:
            group = [el]
            j = i + 1
            while j < len(children) and children[j].tag == "note" and children[j].find("chord") is not None:
                group.append(children[j])
                j += 1
            kept = [n for n in group if n.get("_drop") is None]
            if kept:
                for n in group:
                    if n.get("_drop"):
                        measure.remove(n)
                chord = kept[0].find("chord")
                if chord is not None:
                    kept[0].remove(chord)            # the first surviving note now carries the time
            else:
                lead = group[0]
                for n in group[1:]:
                    measure.remove(n)
                _to_rest(lead)
            i = j
        else:
            i += 1
    for note in measure.iter("note"):
        note.attrib.pop("_drop", None)


def _to_rest(note):
    for tag in ("pitch", "accidental", "tie", "notations", "stem", "beam", "lyric", "notehead"):
        for el in note.findall(tag):
            note.remove(el)
    note.attrib.pop("_drop", None)
    note.insert(0, ET.Element("rest"))


# ---------------------------------------------------------------- the public function
def split_voices(src_path, out_path):
    """Write the S/A/T/B version of `src_path` to `out_path`.

    Returns (mapping, report). mapping is {part_id: [group letters]}, for example
    {"S": ["S"], "A": ["A"], "SA": ["S", "A"]}; report is a list of readable lines.
    Raises VoiceError with a readable message if the score does not have 2 or 4 staves.
    """
    tree = ET.parse(src_path)
    root = tree.getroot()
    if root.tag != "score-partwise":
        raise VoiceError("Only MusicXML in the score-partwise form is supported.")
    staves = _staves_in_order(root)
    if len(staves) < 2:
        raise VoiceError(f"Found {len(staves)} staff. This app expects two vocal staves (SA over TB).")
    if len(staves) > 2:
        log.info("%d staves found; using the first two as the voices and ignoring the rest", len(staves))
    staves = staves[:2]

    new_parts = []                                   # (part_id, groups, element, note count)
    report = []
    for (part, staff), (upper, lower) in zip(staves, (("S", "A"), ("T", "B"))):
        roles = _roles_for_staff(part, staff, upper, lower, report)
        for pid, groups, wanted in ((upper, [upper], {"hi"}),
                                    (lower, [lower], {"lo"}),
                                    (upper + lower, [upper, lower], {"both"})):
            element, sounded = _make_part(part, pid, staff, lambda n, w=wanted: roles.get(n) in w)
            new_parts.append((pid, groups, element, sounded))

    new_parts = [p for p in new_parts if p[3] > 0]
    if not any(p[3] for p in new_parts):
        raise VoiceError("No notes were found in the vocal staves.")

    out = ET.Element("score-partwise", {"version": root.get("version", "3.1")})
    part_list = ET.SubElement(out, "part-list")
    for pid, _groups, _el, _n in new_parts:
        sp = ET.SubElement(part_list, "score-part", {"id": pid})
        ET.SubElement(sp, "part-name").text = pid
    for _pid, _groups, element, _n in new_parts:
        out.append(element)
    ET.ElementTree(out).write(out_path, encoding="utf-8", xml_declaration=True)

    mapping = {pid: groups for pid, groups, _el, _n in new_parts}
    log.info("split %s into parts %s", Path(src_path).name,
             {pid: f"{n} notes" for pid, _g, _e, n in new_parts})
    for line in report:
        log.info("  %s", line)
    return mapping, report
