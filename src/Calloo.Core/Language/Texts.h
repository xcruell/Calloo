#pragma once

#include "Slipway.Core/Language/Phrase.h"

namespace calloo
{

using slipway::Phrase;

// Everything Calloo shows to the user, apart from what Slipway brings along. Every language has a file with
// one of these.
struct Texts
{
    // Commands
    Phrase<> menu;
    Phrase<> open;
    Phrase<> recentFiles;
    Phrase<> nextTab;
    Phrase<> previousTab;
    Phrase<> play;
    Phrase<> pause;
    Phrase<> toStart;
    Phrase<> back;
    Phrase<> forward;
    Phrase<> fullScreen;

    // Main window
    Phrase<> position;
    Phrase<> emptyTitle;
    Phrase<> emptyHint;
    Phrase<> openExample;

    // While practicing
    Phrase<> speed;
    Phrase<> slower;
    Phrase<> faster;
    Phrase<> loop;
    Phrase<> loopStart;
    Phrase<> loopEnd;
    Phrase<> loopHint;
    Phrase<2> loopMeasures;
    Phrase<> getsFaster;
    Phrase<> speedStep;
    Phrase<> targetSpeed;
    Phrase<> metronome;
    Phrase<> countsIn;
    Phrase<> volume;
    Phrase<> parts;
    Phrase<1> partNumber;
    Phrase<2> partOnChannel;
    Phrase<> drums;
    Phrase<> hear;
    Phrase<> see;
    Phrase<> alone;

    // Playing and recording
    Phrase<> playPiano;
    Phrase<> midiKeyboard;
    Phrase<> noMidiKeyboard;
    Phrase<1> midiInUse;
    Phrase<> computerKeys;
    Phrase<> computerKeysHint;
    Phrase<> octave;
    Phrase<> keysOctaveUp;
    Phrase<> keysOctaveDown;
    Phrase<> record;
    Phrase<> stopRecording;
    Phrase<> recording;
    Phrase<> nothingRecorded;
    Phrase<> partlyRecorded;
    Phrase<> notBackedUp;
    Phrase<> newSong;
    Phrase<> newSongHint;
    Phrase<> quartersPerMinute;
    Phrase<> meter;
    Phrase<> detectedKeys;
    Phrase<> detectKeys;
    Phrase<> detectKeysHint;
    Phrase<> straighten;
    Phrase<> recordingsFound;
    Phrase<> recordingsFoundHint;
    Phrase<> restore;
    Phrase<> discard;
    Phrase<> notNow;

    // Practicing
    Phrase<> practice;
    Phrase<> waitsForMe;
    Phrase<> practiceOptions;
    Phrase<> practiceSpots;
    Phrase<> practiceHint;
    Phrase<> ownPartsHint;
    Phrase<> timeWindow;
    Phrase<> timeWindowHint;
    Phrase<> noSpots;
    Phrase<> spotsHint;
    Phrase<1> oneMeasure;
    Phrase<> right;
    Phrase<> offBeat;
    Phrase<> mistakes;
    Phrase<> wentGreat;
    Phrase<> keepGoing;
    Phrase<2> notesHit;
    Phrase<> tooEarly;
    Phrase<> tooLate;
    Phrase<> missed;
    Phrase<> wrong;
    Phrase<> overview;
    Phrase<1> nextSpot;
    Phrase<> practiceSpot;
    Phrase<> practiceNotKept;
    Phrase<> practiceDeleted;
    Phrase<> practiceNotDeleted;
    Phrase<> deletePractice;
    Phrase<> deletePracticeHint;

    // Editing
    Phrase<> edit;
    Phrase<> undo;
    Phrase<> redo;
    Phrase<> deleteNotes;
    Phrase<> selectAll;
    Phrase<> semitoneUp;
    Phrase<> semitoneDown;
    Phrase<> octaveUp;
    Phrase<> octaveDown;
    Phrase<> earlier;
    Phrase<> later;
    Phrase<> grid;
    Phrase<> snap;
    Phrase<> distance;
    Phrase<> changeNotes;
    Phrase<> editHint;
    Phrase<1> notesSelected;
    Phrase<> velocity;
    Phrase<> useVelocity;
    Phrase<> noSuchKeys;
    Phrase<> drumsStay;
    Phrase<1> notesMet;
    Phrase<> fitKeyboard;
    Phrase<> keysOfKeyboard;
    Phrase<> markedKeys;
    Phrase<> markedKeysHint;
    Phrase<> allFit;
    Phrase<2> notesMove;
    Phrase<> splitHands;
    Phrase<> splitHandsHint;
    Phrase<3> handsFound;
    Phrase<> rightHand;
    Phrase<> leftHand;
    Phrase<> paintRight;
    Phrase<> paintLeft;
    Phrase<> simplify;
    Phrase<> mostInChord;
    Phrase<> onlyDoubles;
    Phrase<> fourNotes;
    Phrase<> threeNotes;
    Phrase<> twoNotes;
    Phrase<2> notesGo;
    Phrase<> tryOut;
    Phrase<> apply;

    // Reading songs
    Phrase<1> opening;
    Phrase<1> notOpened;
    Phrase<> notMidi;
    Phrase<> unsupportedMidi;
    Phrase<2> repaired;
    Phrase<1> unfinishedNotes;
    Phrase<1> wrongTrackLengths;
    Phrase<1> cutOffTracks;
    Phrase<1> missingTracks;

    // Saving songs
    Phrase<> saveCopy;
    Phrase<> saveAs;
    Phrase<1> savedAs;
    Phrase<1> notSaved;
    Phrase<1> oldFileRemains;

    // Sound
    Phrase<> drumsMissing;
    Phrase<> soundMissing;
    Phrase<1> soundNotUsed;
    Phrase<> notSoundFont;
    Phrase<> noDevice;
    Phrase<> deviceInUse;
    Phrase<> deviceChanged;

    // Settings
    Phrase<> playback;
    Phrase<> stage;
    Phrase<> noteColors;
    Phrase<> byTrack;
    Phrase<> byHand;
    Phrase<> keyboard;
    Phrase<> neededKeys;
    Phrase<> allKeys;
    Phrase<> fallSpeed;
    Phrase<> glow;
    Phrase<> noteNames;
    Phrase<> namesOnKeys;
    Phrase<> namesOnNotes;
    Phrase<> spelling;
    Phrase<> internationalNames;
    Phrase<> germanNames;
    Phrase<> sound;
    Phrase<> soundHint;
    Phrase<> chooseSound;
    Phrase<> shippedPiano;
    Phrase<> soundDelay;
    Phrase<> soundDelayHint;
    Phrase<> credits;
};

extern const Texts English;
extern const Texts German;
extern const Texts Spanish;
extern const Texts French;
extern const Texts Italian;
extern const Texts Portuguese;
extern const Texts Russian;
extern const Texts Chinese;
extern const Texts Japanese;
extern const Texts Korean;
extern const Texts Polish;
extern const Texts Dutch;
extern const Texts Turkish;
extern const Texts Ukrainian;
extern const Texts Swedish;
extern const Texts Czech;
extern const Texts Norwegian;
extern const Texts Finnish;
extern const Texts Romanian;
extern const Texts Indonesian;
extern const Texts Vietnamese;
extern const Texts Hungarian;

// In the language that Slipway has applied.
[[nodiscard]] const Texts& CurrentTexts() noexcept;

} // namespace calloo
