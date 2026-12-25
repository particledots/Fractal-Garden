// The plugin wrapper: a MIDI effect (AU type aumi, no audio buses, MIDI in and MIDI out), set up like Dotriaconta-tone.
//
// Milestone 3: the trunk plays, locked to Logic. Each block the wrapper reads Logic's play state, tempo, time signature and song
// position and hands them, with the controls and the 64 steps, to the engine's clock (fg::TrunkPlayer), which says which notes
// start and stop and at which sample. The notes go out as MIDI on channel 1; everything else that arrives from Logic passes
// through unchanged. The wrapper also holds the 46 controls, the 64 steps of data and the editor's tab / page / window choice, and
// saves all of them with the Logic project.
//
// Milestone 4: RATE, RATIO, LENGTH, SCALE, KEY, ROOT and ORDER (with Repeat Ends and the Chance mix numbers) are handed to the clock
// every block. The momentary buttons act like this:
//  - RESET: counted on whatever thread changes it (it can be Logic's automation); the audio thread sees the count change and
//    restarts the order at the next step.
//  - ROTATE and TRANSPOSE: counted the same way, then carried out on the window thread (they change the step data for good).
//
// Milestone 5: the clock also gets the Mod mode and is told to send CC 84 (slew) and CC 1 (mod) next to the notes; the CC messages
// are added to the output in the clock's order (CC before the note it belongs to). SHRINK and EXPAND (Resize) are counted and carried
// out like ROTATE, and they also set LENGTH.
// Milestones 6 and 7: BRANCH, PATH, MUTATE, the three MICRO knobs, RESEED (seven buttons) and UNMUTATE.
//  - The audio thread plays the trunk and the branches, and Mutate / Micro Mutate change the trunk copy it plays. Each change to a trunk
//    step is handed to the window thread through a small queue; the window thread (the 20-a-second timer) writes it into the saved steps.
//    A change carries the "epoch" (the edit count the audio thread had copied); one made before an edit is dropped, so a mutation never
//    overwrites something you have just edited.
//  - EDITS (a step edited in the window, LENGTH changed by hand or automation) set the UNMUTATE point and the branch snapshot. ROTATE,
//    TRANSPOSE and RESIZE change the branch snapshot but not the UNMUTATE point. RESEED (not BRANCHES) and Mutate change neither.
//  - UNMUTATE puts the steps and LENGTH back to the UNMUTATE point and rebuilds the branches from it. RESEED: BRANCHES takes a new branch
//    seed and a fresh snapshot of the trunk as it is now.
// Milestone 9: PATTERN LOAD and SAVE (counted like the other buttons, carried out on the window thread) use the slot chosen with PATTERN.
//  - SAVE stores the steps and LENGTH in the slot (overwriting what was there); the 16 slots are saved with the project.
//  - LOAD replaces the steps and LENGTH from the slot (an empty slot does nothing). It is a manual edit: it sets the UNMUTATE point and
//    makes the branches again. The Performance effects are never stored, so a pattern never holds them.
//  - The settings page: MIDI channel, the two CC numbers and the base note are handed to the player every block; RESIZE METHOD, the
//    Reseed filter and the branch-regeneration filter are read when the buttons or edits they change are carried out.
// Then the button is switched off again a few times a second ("act, then pop back"). A project saved while one was on opens with all
// of them off and none of them acts on loading.
//
// Logic does not call a MIDI effect while its transport is stopped (milestone 3 test, both Macs), so everything here only sounds
// while Logic plays. Edits made while stopped are heard the next time it plays.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <fg/Clock.h>
#include <fg/Patterns.h>
#include <fg/Steps.h>
#include "Parameters.h"

#include <atomic>

class FractalGardenProcessor : public juce::AudioProcessor, private juce::Timer, private juce::AudioProcessorValueTreeState::Listener
{
public:
    FractalGardenProcessor();
    ~FractalGardenProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getValueTreeState() { return apvts; }

    // ---- the 64 steps (saved in the plugin state) ----
    fg::StepData getSteps() const;                          // a copy
    void setStep (int index, const fg::Step& step);         // changes one step and saves it into the state
    void rotateTrunk (int direction);                       // +1 RIGHT / -1 LEFT: the first LENGTH steps move one place, for good
    void transposeTrunk (int scaleSteps);                   // +1 UP / -1 DOWN: the first LENGTH steps move one scale step, for good
    void resizeTrunk (int direction);                       // -1 SHRINK / +1 EXPAND: the trunk becomes half / twice as long (LENGTH follows), for good
    int getStepsRevision() const { return stepsRevision.load() + mutationRevision.load(); }   // goes up whenever the steps change (the window repaints on it)

    // ---- the pattern bank (milestone 9) ----
    struct PatternInfo { bool used = false; int length = 8; };
    PatternInfo getPatternInfo (int slot) const;            // for the panel: is the slot full, and how long is its pattern
    int getPatternSlot() const;                             // the slot PATTERN shows, 0 to 15
    void savePatternNow (int slot);                         // what the SAVE button does for a slot (also used by the automatic checks)
    void loadPatternNow (int slot);                         // what the LOAD button does for a slot (an empty slot does nothing)
    int getPatternRevision() const { return patternRevision.load(); }     // goes up whenever a slot or the shared file's state changes

    // ---- factory presets (1.4.0; window thread only) ----
    void loadPreset (int index);                            // the preset's steps, LENGTH, musical controls and seeds; a manual edit, like LOAD
    int getPresetIndex() const;                             // the preset last loaded, -1 = none

    // ---- keyboard entry (1.4.0; never saved, off in a new window) ----
    void setEntry (bool on);                                // on: entry starts at the first step of the page showing
    bool entryOn() const { return entry.load(); }
    int getEntryStep() const { return entryStep.load(); }   // the step the next key goes into

    // ---- sharing one pattern between instances (1.1.0) ----
    void sharePatternNow();                                 // what the SHARE button does: the steps and LENGTH go into the shared file
    void grabPatternNow();                                  // what the GRAB button does: the shared file's steps and LENGTH replace this instance's (like LOAD)
    juce::String getSharedText() const;                     // one line for the panel: the shared file's state, or why the last SHARE / GRAB did not work
    juce::File getSharedPatternFile() const;                // the file SHARE writes and GRAB reads
    void setSharedPatternFolder (const juce::File& folder); // for the automatic checks only (the default is the Music folder)
    // For the automatic checks only: when true, a new instance starts with the old sample pattern (what every version before 1.3.0 started
    // with) instead of the default pattern. The plugin itself never sets it.
    static inline std::atomic<bool> checksStartWithSample { false };
    static fg::StepData startingSteps() { return checksStartWithSample.load() ? fg::StepData::makeSample() : fg::StepData::makeDefault(); }
    int getBranchRevision() const { return branchRevision.load(); }       // goes up whenever the branches are made again (for the automatic checks)

    // ---- branches (read-only, for the TREE) ----
    struct BranchView { int count = 0; int path = 0; std::uint32_t seed = 1; };
    BranchView getBranchView() const;
    void unmutate();                                        // back to the state after the last manual edit (the UNMUTATE button)

    // ---- editor choices (saved in the plugin state) ----
    int getEditorTab() const;
    int getEditorPage() const;
    void setEditorTab (int tab);
    void setEditorPage (int page);

    // ---- what Logic says (read-only, for the header of the window) ----
    struct HostSnapshot
    {
        bool known = false, playing = false, tempoKnown = false;
        double bpm = 120.0;
        bool ppqKnown = false;                  // Logic has given a song position (kept after a stop)
        double ppq = 0.0;                       // in quarter notes, bar 1 beat 1 = 0
        int sigNum = 4, sigDen = 4;
    };
    HostSnapshot getHostSnapshot() const;

    // ---- what the sequencer is doing (read-only, for the playhead, the lights and the STEP read-out) ----
    struct PlayerView
    {
        bool running = false;                   // Logic is playing and gave a song position
        int step = -1;                          // 0 to 63 while running, else -1
        bool gate = false;                      // a note is sounding
        std::uint32_t stepCount = 0, noteCount = 0;     // go up at every step / every note (the window flashes the lights on a change)
        int section = -1;                       // 0 = the trunk is playing, 1 to 7 = that branch, -1 when not running
    };
    PlayerView getPlayerView() const;

private:
    void timerCallback() override;
    void parameterChanged (const juce::String& parameterId, float newValue) override;     // counts presses of the momentary buttons (any thread)
    void switchOff (const char* parameterId);
    void applyPendingButtons();
    void drainKeys();                           // keyboard entry: the played keys, carried out on the window thread
    void enterKey (int midiNote);
    void saveStepsToState();
    void saveStepsQuietly();                    // saves mutated steps without telling the audio thread to copy them again
    void loadStepsFromState();
    void markEdit (bool remakeBranches = true);                            // a manual edit: the UNMUTATE point and the branch snapshot become the steps as they are now
    void renewBranches();                       // the branches are made again from the steps as they are now
    void savePatternBankToState();
    void loadPatternBankFromState();
    void applyLoadedPattern (const fg::StepData& loaded, int length);       // what LOAD and GRAB do with a pattern: a manual edit
    void refreshSharedInfo();                                // looks at the shared file (about once a second, and after SHARE / GRAB)
    enum RegenEdit { kRegenNote, kRegenGate, kRegenSlew, kRegenRatchet, kRegenOnOff, kRegenLength, kRegenResize, kRegenRotate, kRegenTranspose, kNumRegenEdits };
    bool regenOn (RegenEdit) const;             // the settings page's branch-regeneration filter: does this kind of edit make the branches again?
    void reseed (fg::ReseedKind);
    void reseedBranches();
    void oneClick (bool gates);                 // 1.3.0: ALL GATES 100 % (true) or CLEAR RATCHETS (false)
    void drainMutations();
    void saveUndoToState();
    void loadUndoFromState();
    void setLengthQuietly (int length);         // sets LENGTH without it counting as an edit
    void releaseEverything (juce::MidiBuffer& out);     // note-offs for whatever this plugin has started (bypass)

    juce::AudioProcessorValueTreeState apvts;

    mutable juce::CriticalSection stepLock;
    fg::StepData steps;
    std::atomic<int> stepsRevision { 0 };
    std::atomic<int> mutationRevision { 0 };
    fg::StepData undoSteps, branchSource;                       // guarded by stepLock
    fg::PatternBank bank;                                       // the 16 pattern slots, guarded by stepLock
    std::atomic<int> patternRevision { 0 };
    int undoLength = 8;
    std::atomic<int> branchRevision { 0 };
    std::atomic<std::uint32_t> branchSeed { 1 };
    std::atomic<int> lastLengthSeen { 8 };
    std::atomic<bool> lengthEditPending { false };
    fg::Rng reseedRng;

    std::atomic<bool> switchTransientButtonsOff { false };      // set when a saved project is loaded

    std::atomic<bool> hostKnown { false }, hostPlaying { false }, hostTempoKnown { false }, hostPpqKnown { false };
    std::atomic<double> hostBpm { 120.0 }, hostPpq { 0.0 };
    std::atomic<int> hostSigNum { 4 }, hostSigDen { 4 };

    // ---- the audio thread's own things ----
    static constexpr int kMaxEvents = 4096;                     // notes per block (a 1/32 at x8 needs a few dozen even in a huge block)
    fg::TrunkPlayer player;
    fg::StepData audioSteps;                                    // the audio thread's copy of the steps
    int audioStepsRevision = -1;
    std::atomic<float>* rateParam = nullptr;
    std::atomic<float>* ratioParam = nullptr;
    std::atomic<float>* lengthParam = nullptr;
    std::atomic<float>* scaleParam = nullptr;
    std::atomic<float>* keyParam = nullptr;
    std::atomic<float>* rootParam = nullptr;
    std::atomic<float>* orderParam = nullptr;
    std::atomic<float>* modModeParam = nullptr;
    std::atomic<float>* branchParam = nullptr;
    std::atomic<float>* pathParam = nullptr;
    std::atomic<float>* mutateParam = nullptr;
    std::atomic<float>* microRatchetParam = nullptr;
    std::atomic<float>* microSlewParam = nullptr;
    std::atomic<float>* microModParam = nullptr;
    std::atomic<float>* perfRatchetParam = nullptr;     // Performance mode (milestone 8)
    std::atomic<float>* perfSlewParam = nullptr;
    std::atomic<float>* perfMutateParam = nullptr;
    std::atomic<float>* reseedScopeParam = nullptr;
    std::atomic<float>* pendRepeatParam = nullptr;
    std::atomic<float>* chanceParams[fg::ChanceMix::kNumModes] = {};
    std::atomic<float>* chanceRunMinParam = nullptr;
    std::atomic<float>* chanceRunMaxParam = nullptr;
    std::atomic<float>* midiChannelParam = nullptr;     // the settings page (milestone 9)
    std::atomic<float>* ccSlewParam = nullptr;
    std::atomic<float>* ccModParam = nullptr;
    std::atomic<float>* baseNoteParam = nullptr;
    std::atomic<float>* rangeOctavesParam = nullptr;    // 1.2.0
    std::atomic<float>* pitchSnapParam = nullptr;
    std::atomic<float>* bendRangeParam = nullptr;
    std::atomic<float>* resizeMethodParam = nullptr;
    std::atomic<float>* patternSlotParam = nullptr;
    std::atomic<float>* reseedFilterParams[5] = {};     // Note, Gate, Slew, Ratchet, Mod
    std::atomic<float>* regenParams[kNumRegenEdits] = {};
    int audioChannel = 0;                               // the MIDI channel the audio thread is using (0 = not yet known)

    std::atomic<std::uint32_t> orderSeed { 1 };                 // seed of the random orders (saved in the state)
    std::atomic<std::uint32_t> resetCount { 0 };                // goes up at every press of RESET
    std::atomic<int> pendingRotateLeft { 0 }, pendingRotateRight { 0 }, pendingTransposeUp { 0 }, pendingTransposeDown { 0 };
    std::atomic<int> pendingShrink { 0 }, pendingExpand { 0 };
    std::atomic<int> pendingPatternLoad { 0 }, pendingPatternSave { 0 };
    std::atomic<int> pendingPatternShare { 0 }, pendingPatternGrab { 0 };
    std::atomic<int> sharedLength { -1 };                       // LENGTH of the pattern in the shared file, -1 = no usable file
    std::atomic<int> sharedResult { 0 };                        // 0 nothing yet, 1 shared, 2 SHARE failed, 3 grabbed, 4 GRAB: no file, 5 GRAB: file not readable
    juce::File sharedFolder;                                    // empty = the Music folder's Fractal-Garden folder (window thread only)
    juce::Time sharedStamp;
    juce::int64 sharedFileSize = -1;
    int sharedTick = 0;
    std::atomic<int> pendingUnmutate { 0 }, pendingReseedAll { 0 }, pendingReseedBranches { 0 }, pendingReseedNote { 0 }, pendingReseedGate { 0 },
                     pendingReseedSlew { 0 }, pendingReseedRatchet { 0 }, pendingReseedMod { 0 };
    std::atomic<int> pendingGatesFull { 0 }, pendingRatchetsClear { 0 };

    // keyboard entry: note-ons (note + 1) and note-offs (-(note + 1)) from the audio thread; 0 = all notes off
    static constexpr int kKeyQueue = 256;
    juce::AbstractFifo keyFifo { kKeyQueue };
    int keyBuffer[kKeyQueue] {};
    std::atomic<bool> entry { false };
    std::atomic<int> entryStep { 0 };
    bool keysDown[128] {};                      // window thread
    bool keyWritten = false;                    // a key has been written and its release will move on

    // changes the audio thread made to trunk steps, waiting for the window thread
    static constexpr int kMutationQueue = 1024;
    juce::AbstractFifo mutationFifo { kMutationQueue };
    fg::MutationEvent mutationBuffer[kMutationQueue];
    fg::StepData audioBranchSource;
    int audioBranchRevision = -1;
    fg::NoteEvent events[kMaxEvents];
    juce::MidiBuffer outBuffer;
    std::atomic<double> sampleRate { 44100.0 };
    std::atomic<bool> panicPending { false };                   // set by prepareToPlay: the first block sends all-notes-off

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FractalGardenProcessor)
};
