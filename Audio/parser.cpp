#include <iostream>
#include <string>
#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <vector>
#include <cstddef>
#include "parser.h"
#include "tinyxml2.h"

using namespace std;
using namespace tinyxml2;

// MusicXML processing functions
int StepToSemitone(string stepValue) // Function to convert step value to semitone offset - XH
{
    if (stepValue == "C") 
        { return 0; }
    else if (stepValue == "D") 
        { return 2; } 
    else if (stepValue == "E")
        { return 4; }
    else if (stepValue == "F")
        { return 5; }
    else if (stepValue == "G") 
        { return 7; }
    else if (stepValue == "A") 
        { return 9; }
    else if (stepValue == "B") 
        { return 11; }

    return -1;
}
int Get_Midi_Pitch(XMLElement* pitch)
{
    // Missing pitch information.
    if (pitch == nullptr)
    { return -1; }

    XMLElement* step = pitch->FirstChildElement("step");
    XMLElement* octave = pitch->FirstChildElement("octave");
    XMLElement* alter = pitch->FirstChildElement("alter");

    // A pitched note must specify both
    // a valid step and an octave.
    if (step == nullptr ||
        step->GetText() == nullptr ||
        octave == nullptr ||
        octave->GetText() == nullptr)
    { return -1; }

    const string stepValue = step->GetText();
    const int semitone = StepToSemitone(stepValue);

    if (semitone < 0)
    { return -1; }

    int octaveValue = 0;

    if (octave->QueryIntText(&octaveValue) != XML_SUCCESS)
    { return -1; }

    int alterValue = 0;

    if (alter != nullptr && alter->QueryIntText(&alterValue) != XML_SUCCESS)
    { return -1; }

    const int midiPitch = (octaveValue + 1) * 12 + semitone + alterValue;

    if (midiPitch < 0 || midiPitch > 127)
    { return -1; }

    return midiPitch;
}
int Get_Note_Voice(XMLElement* noteElement) // Function to extract the voice number from a note element - XH
{
    if (noteElement == nullptr)
    {
        return 1;
    }

    XMLElement* voice =
        noteElement->FirstChildElement("voice");

    if (voice == nullptr)
    {
        return 1;
    }

    return voice->IntText(1);
}
double Get_Note_Beats(XMLElement* element, int divisionsValue) // Function to extract the duration of a note in beats - XH
{
    if (element == nullptr || divisionsValue <= 0)
    {
        return 0;
    }

    XMLElement* duration = element->FirstChildElement("duration");

    if (duration == nullptr)
    {
        return 0;
    }

    int durationValue = duration->IntText(0);

    return static_cast<double>(durationValue) / divisionsValue;
}
bool Build_Performed_Score(const XML_Score& originalScore, const vector<size_t>& playbackOrder, XML_Score& performedScore) // Function to build the performed score based on repeats and endings - XH
{
    if (playbackOrder.empty())
    {
        cout << "Error: Playback order is empty." << endl;
        return false;
    }

    if (&originalScore == &performedScore)
    {
        cout << "Error: Original and performed scores must be different objects." << endl;
        return false;
    }

    // Construct the new score separately so a failure
    // does not leave a partially constructed result.
    XML_Score newScore; 

    newScore.tempo = originalScore.tempo;
    newScore.measures.reserve(playbackOrder.size());

    double currentBeat = 0.0;

    for (size_t index : playbackOrder)
    {
        // Verify the requested measure exists.
        if (index >= originalScore.measures.size())
        {
            cout << "Error: Invalid playback measure index." << endl;
            return false;
        }

        const XML_Measure& source = originalScore.measures[index];

        if (!isfinite(source.lengthBeats) ||
            source.lengthBeats < 0.0 ||
            !isfinite(source.startBeat))
        {
            cout << "Error: Invalid measure timing." << endl;
            return false;
        }

        // Copy the original measure's musical data.
        XML_Measure performedMeasure = source;

        // Assign its new position in the performance.
        performedMeasure.startBeat = currentBeat;

        // No need to retain repeat instructions
        // after the playback order has been resolved.
        performedMeasure.repeatForward = false;
        performedMeasure.repeatBackward = false;
        performedMeasure.endingNumber = 0;

        // Shift every note to the new measure position.
        for (XML_Note& note : performedMeasure.notes)
        {
            if (!isfinite(note.startBeat) ||
                !isfinite(note.durationBeats) ||
                note.durationBeats < 0.0)
            {
                cout << "Error: Invalid note timing." << endl;
                return false;
            }

            const double relativeStart = note.startBeat - source.startBeat;

            // Verify the note begins within its written measure.
            const double tolerance = 1e-6;

            if (relativeStart < -tolerance || relativeStart >= source.lengthBeats + tolerance)
            {
                cout << "Error: Note begins outside measure " << source.measureNumber << endl;
                return false;
            }

            // Preserve the note's position within
            // its original measure.
            note.startBeat = currentBeat + relativeStart;
        }

        newScore.measures.push_back( move(performedMeasure) );

        // Advance by the performed measure length.
        currentBeat += source.lengthBeats;

        if (!isfinite(currentBeat))
        {
            cout << "Error: Playback duration overflow." << endl;
            return false;
        }
    }

    // Replace the destination only after success.
    performedScore = move(newScore);

    return true;
}
bool Read_Repeat_Flags(XMLElement* measureElement, XML_Measure& measure, int& activeEnding) // Function to read repeat flags from a measure element - XH
{
    if (measureElement == nullptr)
    {
        return false;
    }

    // Process left barlines.
    for (XMLElement* barline = measureElement->FirstChildElement("barline");
         barline != nullptr;
         barline = barline->NextSiblingElement("barline"))
    {
        const char* location = barline->Attribute("location");

        if (location == nullptr || string(location) != "left")
        { continue; }

        XMLElement* ending = barline->FirstChildElement("ending");

        if (ending == nullptr)
        { continue; }

        const char* type = ending->Attribute("type");
        const char* number = ending->Attribute("number");

        if (type != nullptr && string(type) == "start")
        {
            if (number != nullptr &&
                (string(number) == "1" || string(number) == "2"))
            {
                activeEnding = stoi(number);
            }
            else
            {
                cout << "Warning: Unsupported ending number." << endl;
                return false;
            }
        }
    }

    // The current measure belongs to this ending.
    measure.endingNumber = activeEnding;

    // Process repeat signs and right barlines.
    for (XMLElement* barline = measureElement->FirstChildElement("barline");
         barline != nullptr;
         barline = barline->NextSiblingElement("barline"))
    {
        XMLElement* repeat = barline->FirstChildElement("repeat");

        if (repeat != nullptr)
        {
            const char* direction = repeat->Attribute("direction");

            if (direction != nullptr)
            {
                if (string(direction) == "forward")
                { measure.repeatForward = true; }

                else if (string(direction) == "backward")
                { measure.repeatBackward = true; }
            }
        }

        const char* location = barline->Attribute("location");

        // Right barlines end the current measure.
        if (location != nullptr && string(location) == "left")
        { continue; }

        XMLElement* ending = barline->FirstChildElement("ending");

        if (ending == nullptr)
        { continue; }

        const char* type = ending->Attribute("type");
        const char* number = ending->Attribute("number");

        if (type == nullptr)
        { continue; }

        if (string(type) == "start")
        {
            // An ending beginning at the right barline
            // applies to the following measure.
            if (number != nullptr &&
                (string(number) == "1" || string(number) == "2"))
            {
                activeEnding = stoi(number);
            }
            else
            {
                cout << "Warning: Unsupported ending number." << endl;
                return false;
            }
        }
        else if (string(type) == "stop" || string(type) == "discontinue")
        {
            // The current measure remains part of the
            // ending, but the next measure does not.
            activeEnding = 0;
        }
    }

    return true;
}
void Read_Tie_Flags(XMLElement* noteElement, bool& tieStart, bool& tieStop)
{
    tieStart = false;
    tieStop = false;

    if (noteElement == nullptr)
    {
        return;
    }

    // Read playback tie information.
    for (XMLElement* tie = noteElement->FirstChildElement("tie"); tie != nullptr; tie = tie->NextSiblingElement("tie"))
    {
        const char* type = tie->Attribute("type");

        if (type == nullptr)
        {
            continue;
        }

        string tieType = type;

        if (tieType == "start")
        {
            tieStart = true;
        }
        else if (tieType == "stop")
        {
            tieStop = true;
        }
    }

    // Read notation-based tie information.
    XMLElement* notations = noteElement->FirstChildElement("notations");

    for (; notations != nullptr; notations = notations->NextSiblingElement("notations"))
    {
        for (XMLElement* tied = notations->FirstChildElement("tied"); tied != nullptr; tied = tied->NextSiblingElement("tied"))
        {
            const char* type = tied->Attribute("type");

            if (type == nullptr)
            {
                continue;
            }

            string tieType = type;

            if (tieType == "start")
            {
                tieStart = true;
            }
            else if (tieType == "stop")
            {
                tieStop = true;
            }
            else if (tieType == "continue")
            {
                tieStart = true;
                tieStop = true;
            }
        }
    }
}
void Merge_Ties(XML_Score& score) // Function to merge tied notes in the score - XH
{ // TO BE CALLED AFTER ALL NOTES HAVE BEEN ADDED TO THE UPDATED SCORE - XH
    const double tolerance = 1e-6;

    // Collect pointers to all parsed notes.
    vector<XML_Note*> notes;

    for (XML_Measure& measure : score.measures)
    {
        for (XML_Note& note : measure.notes)
        {
            notes.push_back(&note);
        }
    }

    // Sort notes chronologically.
    sort(notes.begin(), notes.end(), 
        [](const XML_Note* a, const XML_Note* b)
        {
            return a->startBeat < b->startBeat;
        });

    // Track notes absorbed into an earlier tied note.
    unordered_set<const XML_Note*> absorbedNotes;

    // Examine each possible continuation.
    for (size_t i = 0; i < notes.size(); ++i)
    {
        XML_Note* current = notes[i];

        if (!current->tieStop)
        {
            continue;
        }

        // Search earlier notes for the matching tie start.
        for (size_t j = i; j > 0; --j)
        {
            XML_Note* previous = notes[j - 1];

            if (absorbedNotes.count(previous) != 0)
            {
                continue;
            }

            if (!previous->tieStart)
            {
                continue;
            }

            // Both notes must belong to the same
            // musical part, staff, voice, and pitch.
            if (previous->partID != current->partID ||
                previous->staff != current->staff ||
                previous->voice != current->voice ||
                previous->pitch != current->pitch)
            {
                continue;
            }

            // Confirm that the notes connect in time.
            const double previousEnd = previous->startBeat + previous->durationBeats;

            if (fabs(previousEnd - current->startBeat) > tolerance)
            {
                continue;
            }

            // Extend the earlier note.
            previous->durationBeats += current->durationBeats;

            // Preserve continuation of longer tie chains.
            previous->tieStart = current->tieStart;
            previous->tieStop = false;

            absorbedNotes.insert(current);

            break;
        }
    }

    // Remove the notes that were combined.
    for (XML_Measure& measure : score.measures)
    {
        auto& measureNotes = measure.notes;

        measureNotes.erase(
            remove_if(
                measureNotes.begin(),
                measureNotes.end(),
                [&](const XML_Note& note)
                {
                    return absorbedNotes.count(&note) != 0;
                }
            ),
            measureNotes.end()
        );
    }
}
void Add_Measure_to_Score(XML_Score& score, const XML_Measure& measure)
{
    XML_Measure* existingMeasure = Find_Measure(score, measure.measureNumber);

    if (existingMeasure != nullptr)
    {
        // Measure already exists.
        // Add the new measure's notes to it.
        for (const XML_Note& note : measure.notes)
        {
            Add_Note_to_Measure(*existingMeasure, note);
        }

        existingMeasure->lengthBeats = max(existingMeasure->lengthBeats, measure.lengthBeats);
    }
    else
    {
        // Measure doesn't exist yet.
        score.measures.push_back(measure);
    }
}
void Add_Note_to_Measure(XML_Measure& measure, const XML_Note& note) // Function to add a note to a measure - XH
{
    measure.notes.push_back(note);
}
void Process_Note(XMLElement* noteElement, XML_Measure& measure, double& currentBeat, double& previousNoteStartBeat, int divisionsValue, const string& partID)
{
    XMLElement* rest = noteElement->FirstChildElement("rest");
    XMLElement* chord = noteElement->FirstChildElement("chord");
    XMLElement* pitch = noteElement->FirstChildElement("pitch");

    bool isRest = (rest != nullptr);
    bool isChord = (chord != nullptr);
    double noteStartBeat;

    if (isChord)
    {
        noteStartBeat = previousNoteStartBeat;
    }
    else
    {
        noteStartBeat = currentBeat;
        previousNoteStartBeat = currentBeat;
    }

    double durationBeats = Get_Note_Beats( noteElement, divisionsValue );

    // Rests advance time
    // but do not create notes

    if (isRest)
    {
        currentBeat += durationBeats;
        return;
    }

    // A note without pitch is not something currently wanted in the score.
    if (pitch == nullptr)
    {
        if (!isChord)
        {
            currentBeat += durationBeats;
        }
        return;
    }

    int pitchValue = Get_Midi_Pitch(pitch);
    int voiceValue = Get_Note_Voice(noteElement);

    // Invalid pitch: preserve its rhythmic duration
    // without generating an incorrect sounding note.
    if (pitchValue < 0)
    {
        cout << "Warning: Invalid pitch in Part "
             << partID
             << ", Measure " << measure.measureNumber
             << ", Voice " << voiceValue
             << ", Start beat " << noteStartBeat
             << ". Replacing with silence." << endl;

        if (!isChord)
        {
            currentBeat += durationBeats;
        }

        return;
    }

    XML_Note note = Mxml_Note_to_Struct( noteStartBeat, durationBeats, pitchValue, voiceValue );

    note.partID = partID; // Assign the part ID to the note

    XMLElement* staffElement = noteElement->FirstChildElement("staff");
    if (staffElement != nullptr)
    {
        note.staff = staffElement->IntText(1); // Default to 1 if not specified
    }

    Read_Tie_Flags(noteElement, note.tieStart, note.tieStop);
    Add_Note_to_Measure( measure, note );

    if (!isChord)
    {
        currentBeat += durationBeats;
    }
}
void Process_Backup(XMLElement* backupElement, double& currentBeat, int divisionsValue)
{
    double durationBeats = Get_Note_Beats( backupElement, divisionsValue );
    
    currentBeat -= durationBeats;
}
void Process_Forward(XMLElement* forwardElement, double& currentBeat, int divisionsValue)
{
    double durationBeats = Get_Note_Beats( forwardElement, divisionsValue );
    
    currentBeat += durationBeats;
}
vector<size_t> Build_Playback_Order(const XML_Score& score) // Function to build the playback order of the score based on repeats and endings - XH
{
    vector<size_t> playbackOrder;
    const size_t measureCount = score.measures.size();

    if (measureCount == 0)
    { return playbackOrder; }

    // Track backward repeat signs already taken.
    vector<bool> repeatCompleted(measureCount, false);

    size_t currentMeasure = 0;
    size_t repeatStart = 0;

    // First or second traversal of a repeat section.
    int repeatPass = 1;

    // Track whether we are currently in a repeat section.
    bool inRepeatSection = false;

    // Basic safety limit for malformed repeat structures.
    const size_t maxSteps = measureCount * 8 + 16;
    size_t steps = 0;

    while (currentMeasure < measureCount)
    {
        if (++steps > maxSteps)
        {
            cout << "Error: Playback traversal limit reached."
                 << endl;

            return {};
        }

        const XML_Measure& measure =
            score.measures[currentMeasure];

        // Handle the beginning of a repeat.
        if (measure.repeatForward)
        {
            if (!inRepeatSection)
            {
                repeatStart = currentMeasure;
                repeatPass = 1;
                inRepeatSection = true;
            }
            else if (currentMeasure != repeatStart)
            {
                cout << "Error: Nested repeats are not supported."
                     << endl;

                return {};
            }
        }

        // Determine whether the current measure belongs
        // to the current traversal.
        bool playMeasure = true;

        if (measure.endingNumber != 0 &&
            measure.endingNumber != repeatPass)
        {
            playMeasure = false;
        }

        if (playMeasure)
        {
            playbackOrder.push_back(currentMeasure);
        }

        // Process backward repeat instructions.
        if (measure.repeatBackward)
        {
            if (!repeatCompleted[currentMeasure])
            {
                repeatCompleted[currentMeasure] = true;

                repeatPass = 2;
                inRepeatSection = true;

                currentMeasure = repeatStart;
                continue;
            }

            // The second traversal has finished.
            inRepeatSection = false;

            // Preserve pass 2 for a following second ending.
            repeatPass = 2;

            // Default start for a future implicit repeat.
            repeatStart = currentMeasure + 1;
        }

        ++currentMeasure;
    }

    return playbackOrder;
}
XML_Measure Mxml_Measure_to_Struct(int measureNumber, double startBeat) // Function to convert measure information to struct - XH
{
    XML_Measure measure;

    measure.measureNumber = measureNumber;
    measure.startBeat = startBeat;

    // Test point
    // cout << "Converted Measure to struct: " << endl;
    // cout << "Measure Number: " << measure.measureNumber << endl;

    return measure;
}
XML_Note Mxml_Note_to_Struct(double startBeat, double durationBeats, int pitch, int voice) // Function to convert note information to struct - XH
{
    XML_Note note;

    note.startBeat = startBeat;
    note.durationBeats = durationBeats;
    note.pitch = pitch;
    note.voice = voice;

    // Test point
    // cout << "Converted Note to struct: " << endl;
    // cout << "Start Time: " << note.startBeat << endl;
    // cout << "Duration: " << note.durationBeats << endl;
    // cout << "Pitch: " << note.pitch << endl;
    // cout << "Voice: " << note.voice << endl;

    return note;
}
XML_Measure* Find_Measure(XML_Score& score, int measureNumber)
{
    for (XML_Measure& measure : score.measures)
    {
        if (measure.measureNumber == measureNumber)
        {
            return &measure;
        }
    }

    return nullptr;
}


// MusicXML Parser function
bool Mxml_Reader(string xmlFile, XML_Score& score) // Function to read MusicXML file and extract note information - XH
{
    XMLDocument doc;

    if (doc.LoadFile(xmlFile.c_str()) != XML_SUCCESS)
    {
        cout << "Could not load MusicXML file.\n"; // Error Alert
        return false;
    }

    XMLElement* root = doc.FirstChildElement("score-partwise");

    if (root == nullptr)
    {
        cout << "Invalid MusicXML file: Missing <score-partwise> root element.\n"; // Error Alert
        return false;
    }

    // take tempo and divisions from the first measure of the first part
    XMLElement* firstPart = root->FirstChildElement("part");

    if (firstPart == nullptr)
    {
        cout << "Invalid MusicXML file: Missing <part> element.\n"; // Error Alert
        return false;
    }

    score.tempo = 120.0; // Default tempo if not specified
    XMLElement* firstMeasure = firstPart->FirstChildElement("measure");

    if (firstMeasure != nullptr)
    {
        for (XMLElement* direction = firstMeasure->FirstChildElement("direction"); direction != nullptr; direction = direction->NextSiblingElement("direction"))
        {
            XMLElement* sound = direction->FirstChildElement("sound");
            if (sound != nullptr)
            {
                double tempoValue = sound->DoubleAttribute("tempo", 0);
                if (tempoValue > 0 && isfinite(tempoValue))
                {
                    score.tempo = tempoValue;
                    break; // Found a valid tempo, no need to check further
                }
            }
        }
   
    }


    // Part processing loop

    int partIndex = 0; // Get the part index (default to 0 if not specified)
    vector<vector<XML_Measure>> parsedParts; 

    for (XMLElement* part = root->FirstChildElement("part"); part != nullptr; part = part->NextSiblingElement("part"))
    {
        int divisionsValue = 1;
        int activeEnding = 0; // Track the current active ending number for the part
        int beatsPerMeasure = 4; // Default to 4 beats per measure
        int beatType = 4; // Default to quarter note as the beat type
        double partCurrentBeat = 0.0; // Reset current time for each part
        double prevNoteStartBeat = 0.0; // Reset previous note time for each part

        vector<XML_Measure> partMeasures; // Store measures for the current part

        const char* partID = part->Attribute("id");
        const string partIDStr = partID != nullptr ? partID : "Part" + to_string(partIndex);


        for (XMLElement* measure = part->FirstChildElement("measure"); measure != nullptr; measure = measure->NextSiblingElement("measure"))
        {

            int measureNumber = measure->IntAttribute("number"); 
            double measureStartBeat = partCurrentBeat; // Initialize measure start beat
            double measureCursorBeat = measureStartBeat; // Initialize measure cursor beat
            double measureMaxBeat = measureStartBeat; // Initialize measure max beat

            XML_Measure currentMeasure = Mxml_Measure_to_Struct(measureNumber, measureStartBeat);
            
            // Check whether MusicXML identifies this as an implicit measure.
            const char* implicitAttribute = measure->Attribute("implicit");
            const bool isImplicit = implicitAttribute != nullptr && string(implicitAttribute) == "yes";
            
            XMLElement* attributes = measure->FirstChildElement("attributes");
            
            if (!Read_Repeat_Flags(measure, currentMeasure, activeEnding)) // Read repeat flags for the measure
            {
                cout << "Error: Failed to read repeat flags for measure " << measureNumber << ".\n";
                return false;
            }

            if (attributes != nullptr)
            {
                XMLElement* divisions = attributes->FirstChildElement("divisions");
                
                if (divisions != nullptr)
                {
                    int newDivisionsValue = divisions->IntText(0);
                    
                    if (newDivisionsValue > 0)
                    {
                        divisionsValue = newDivisionsValue;
                    }
                    
                    else
                    {
                        cout << "Warning: Invalid divisions value in measure " << measureNumber << ". Using previous valid value: " << divisionsValue << endl;
                    }
                    // Test point cout << "Updated divisions: " << divisionsValue << endl;
                }

                XMLElement* timeElement = attributes->FirstChildElement("time");

                if (timeElement != nullptr)
                {
                    XMLElement* beatsElement = timeElement->FirstChildElement("beats");
                    XMLElement* beatTypeElement = timeElement->FirstChildElement("beat-type");

                    if (beatsElement != nullptr && beatTypeElement != nullptr)
                    {
                        const int newBeats = beatsElement->IntText(0);
                        const int newBeatType = beatTypeElement->IntText(0);

                        if (newBeats > 0 && newBeatType > 0)
                        {
                            beatsPerMeasure = newBeats;
                            beatType = newBeatType;
                        }
                        else
                        {
                            cout << "Warning: Invalid time signature in measure " << measureNumber << ". Using previous valid values: " << beatsPerMeasure << "/" << beatType << endl;
                            cout << "Retaining previous time signature: " << beatsPerMeasure << "/" << beatType << endl;
                        }
                    }
                }

            }

            // Process notes, backup, and forward elements within the measure

            for (XMLElement* element = measure->FirstChildElement(); element != nullptr; element = element->NextSiblingElement())
            {
                if (string(element->Name()) == "note")
                {
                    const size_t prevNoteCount = currentMeasure.notes.size();

                    Process_Note(element, currentMeasure, measureCursorBeat, prevNoteStartBeat, divisionsValue, partIDStr);
                    
                    if (currentMeasure.notes.size() > prevNoteCount)
                    {
                        const XML_Note& note = currentMeasure.notes.back();
                        
                        measureMaxBeat = max(measureMaxBeat, note.startBeat + note.durationBeats); 
                    }
                }

                else if (string(element->Name()) == "backup")
                {
                    Process_Backup(element, measureCursorBeat, divisionsValue);
                }

                else if (string(element->Name()) == "forward")
                {
                    Process_Forward(element, measureCursorBeat, divisionsValue);
                }

                measureMaxBeat = max(measureMaxBeat, measureCursorBeat);

            }

            const double nominalMeasureLength = static_cast<double>(beatsPerMeasure) * (4.0 / static_cast<double>(beatType));
            const double occupiedLength = measureMaxBeat - measureStartBeat;

            // Determine the measure duration.
            if (isImplicit)
            {
                // Preliminary handling for potentially shortened measures.
                currentMeasure.lengthBeats = occupiedLength;
            }
            else
            {
                // Preserve the expected length of ordinary measures.
                currentMeasure.lengthBeats = max(occupiedLength, nominalMeasureLength);
            }

            // Test point
            partCurrentBeat = measureStartBeat + currentMeasure.lengthBeats; // Update part current beat for the next measure
            prevNoteStartBeat = partCurrentBeat; // Update previous note start beat for the next measure


            partMeasures.push_back(currentMeasure);
        }

        parsedParts.push_back(partMeasures);
        partIndex++;
    }

    // Determine number of measure positions
    size_t measureCount = 0;

    for (const auto& partMeasures : parsedParts)
    {
        measureCount = max(measureCount, partMeasures.size());
    }

    // Find greatest occupied duration (per measure)
    vector<double> sharedLengths(measureCount, 0.0);

    for (const auto& partMeasures : parsedParts)
    {
        for (size_t i = 0; i < partMeasures.size(); ++i)
        {
            sharedLengths[i] = max(sharedLengths[i], partMeasures[i].lengthBeats);
        }
    }

    // Create shared timeline
    vector<double> sharedStarts(measureCount, 0.0);
    double currentStart = 0.0;

    for (size_t i = 0; i < measureCount; ++i)
    {
        sharedStarts[i] = currentStart;
        currentStart += sharedLengths[i];
    }

    // Reconstruct score with shared timeline
    score.measures.clear();
    score.measures.resize(measureCount);

    for (size_t i = 0; i < measureCount; ++i)
    {
        XML_Measure& target = score.measures[i];

        // Preserve the first part's written measure number
        // when a corresponding measure is available.
        if (!parsedParts.empty() && i < parsedParts.front().size())
        {
            target.measureNumber = parsedParts.front()[i].measureNumber;
        }
        else
        {
            target.measureNumber =
                static_cast<int>(i + 1);
        }
    

        // Stable position in the original written score.
        target.sourceIndex = i;

        target.startBeat = sharedStarts[i];
        target.lengthBeats = sharedLengths[i];
    }

    for (const auto& partMeasures : parsedParts)
    {
        for (size_t i = 0; i < partMeasures.size(); ++i)
        {   
            const XML_Measure& source = partMeasures[i];
            XML_Measure& target = score.measures[i];

            target.repeatForward = target.repeatForward || source.repeatForward;
            target.repeatBackward = target.repeatBackward || source.repeatBackward;

            if (source.endingNumber != 0)
            {
                if (target.endingNumber == 0)
                {
                  target.endingNumber = source.endingNumber;
                }
                else if (target.endingNumber != source.endingNumber)
                {
                    cout << "Warning: Conflicting ending numbers "
                    << "between MusicXML parts at measure index "
                    << i << endl;
                }
            }

            // Shift this part's notes onto the shared timeline.
            const double beatOffset = sharedStarts[i] - source.startBeat;

            for (const XML_Note& originalNote : source.notes)
            {
                XML_Note adjustedNote = originalNote;

                adjustedNote.startBeat += beatOffset;

                target.notes.push_back(adjustedNote);
            }
        }
    }
    
    return true;
}
// Call Merge_Ties after all notes have been added to the score
//      and playback order is established - XH