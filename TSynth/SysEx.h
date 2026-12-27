// Patches and parameters over USB MIDI SysEx, for the patch editor at electrotechnique.cc/editor/
//
//   F0 7D 45 54 02 <command> <data...> F7
//
// The commands are the same as Momentum's (SysEx.h there), but not the data: TSynth's patches hold the
// values themselves, not control positions, so values are sent as text, in the units of patch files.
//
// A place is a patch number less 1, in two bytes: place >> 7, place & 127. 127, 127 is no place: the
// patch isn't one on the SD card. A parameter's ID is its position in a patch file, where 0 is the name.
// The rate of an LFO that's synced to MIDI clock is x and then its cycles per beat, as in x0.5, except
// in a patch, which is the text of a patch file: see getCurrentPatchData().
//
//   To the synth                            From the synth
//   01 Hello                                41 protocol version, last ID + 1, place, SD card present,
//                                              firmware version
//   02 Request the current patch            42 place, patch (with edits that aren't saved)
//   03 Set a parameter: ID, value           43 ID, value: changed, but not by 03
//   04 Load a patch, without saving it
//   05 Save: place, name                    45 place, patch list changed: another patch was recalled,
//                                              saved, deleted or initialised on the synth
//   06 Request the patch names              46 place, name
//   07 Recall: place                        7F command, SysexStatus: the result of 03 (only if it
//                                              failed), 04, 05, 07, and 06 (after the last name)
//
// 43 and 45 are only sent once an editor has said Hello. A new patch is saved in the place after the last.
//
// Everything here runs in the main loop: the handler from usbMIDI.read(), sysexService() from loop().
// SysEx must never be sent from the display thread or an interrupt.
//
// Included once, from TSynth.ino.

#ifndef TSYNTH_SYSEX_H
#define TSYNTH_SYSEX_H

// 7D is the manufacturer ID for non-commercial use, then "ET", then 02 for TSynth (01 is Momentum)
const uint8_t SYSEX_HEADER[] = {0xF0, 0x7D, 0x45, 0x54, 0x02};
#define SYSEX_PROTOCOL 1
#define SYSEX_IDS 50           // Last ID + 1
#define SYSEX_NO_PLACE 0x3FFF
#define SYSEX_TEXT_MAX 600     // A patch is about 250 characters
#define SYSEX_FIELD_MAX 18     // Longest name or value that recallPatchData() can read back

enum SysexCommand : uint8_t
{
  SYSEX_HELLO = 0x01,
  SYSEX_GET_PATCH = 0x02,
  SYSEX_SET_PARAMETER = 0x03,
  SYSEX_LOAD_PATCH = 0x04,
  SYSEX_SAVE = 0x05,
  SYSEX_GET_NAMES = 0x06,
  SYSEX_RECALL = 0x07,
  SYSEX_HELLO_REPLY = 0x41,
  SYSEX_PATCH = 0x42,
  SYSEX_PARAMETER_CHANGED = 0x43,
  SYSEX_PATCH_CHANGED = 0x45,
  SYSEX_NAME = 0x46,
  SYSEX_RESULT = 0x7F
};

enum SysexStatus : uint8_t
{
  SYSEX_OK = 0,
  SYSEX_BAD_MESSAGE = 1,
  SYSEX_OUT_OF_RANGE = 2, // Parameter ID or value
  SYSEX_NO_CARD = 3,
  SYSEX_BAD_PLACE = 4,
  // 5 is used by Momentum
  SYSEX_BUSY = 6, // On a page that saves, renames or deletes
  SYSEX_WRITE_FAILED = 7
};

#define SX_GROUP groupvec[activeGroupIndex]

struct SysexParameter
{
  uint8_t id;      // Position in a patch file
  uint8_t control; // Its CC, for knob pick-up. 0 if it has none
  float min, max;
  float (*get)();
  void (*set)(float value);
};

// Everything in a patch file except the name, the tempo (7-9) and the PWM source (16), which
// the PWM rate decides
const SysexParameter SYSEX_PARAMETERS[] = {
    {1, CCoscLevelA, 0, 1, [] { return SX_GROUP->getOscLevelA(); }, [](float v) { updateOscLevelA(v); }},
    {2, CCoscLevelB, 0, 1, [] { return SX_GROUP->getOscLevelB(); }, [](float v) { updateOscLevelB(v); }},
    {3, CCnoiseLevel, -1, 1, [] { return SX_GROUP->getPinkNoiseLevel() - SX_GROUP->getWhiteNoiseLevel(); }, [](float v) { updateNoiseLevel(v); }},
    {4, CCunison, 0, 2, [] { return (float)SX_GROUP->params().unisonMode; }, [](float v) { updateUnison(v); }},
    {5, CCoscfx, 0, 2, [] { return (float)SX_GROUP->getOscFX(); }, [](float v) { updateOscFX(v); }},
    {6, CCdetune, 0, 1, [] { return SX_GROUP->params().detune; }, [](float v) { updateDetune(v, SX_GROUP->params().chordDetune); }},
    {10, 0, 0, 1, [] { return SX_GROUP->getKeytrackingAmount(); }, [](float v) { updateKeyTracking(v); }},
    {11, CCglide, 0, 1, [] { return SX_GROUP->params().glideSpeed; }, [](float v) { updateGlide(v); }},
    {12, CCpitchA, -24, 24, [] { return (float)SX_GROUP->params().oscPitchA; }, [](float v) { updatePitchA(v); }},
    {13, CCpitchB, -24, 24, [] { return (float)SX_GROUP->params().oscPitchB; }, [](float v) { updatePitchB(v); }},
    {14, CCoscwaveformA, 0, WAVEFORM_HARMONIC, [] { return (float)SX_GROUP->getWaveformA(); }, [](float v) { updateWaveformA(v); }},
    {15, CCoscwaveformB, 0, WAVEFORM_HARMONIC, [] { return (float)SX_GROUP->getWaveformB(); }, [](float v) { updateWaveformB(v); }},
    {17, CCpwA, 0, 1, [] { return SX_GROUP->getPwmAmtA(); }, [](float v) { updatePWA(SX_GROUP->getPwA(), v); }},
    {18, CCpwB, 0, 1, [] { return SX_GROUP->getPwmAmtB(); }, [](float v) { updatePWB(SX_GROUP->getPwB(), v); }},
    {19, CCpwmRate, PWMRATE_PW_MODE, 20, [] { return SX_GROUP->getPwmRate(); }, [](float v) { updatePWMRate(v); }},
    {20, CCpwA, -1, 1, [] { return SX_GROUP->getPwA(); }, [](float v) { updatePWA(v, SX_GROUP->getPwmAmtA()); }},
    {21, CCpwB, -1, 1, [] { return SX_GROUP->getPwB(); }, [](float v) { updatePWB(v, SX_GROUP->getPwmAmtB()); }},
    {22, CCfilterres, 0.7, 15, [] { return SX_GROUP->getResonance(); }, [](float v) { updateFilterRes(v); }},
    {23, CCfilterfreq, 20, 12000, [] { return SX_GROUP->getCutoff(); }, [](float v) { updateFilterFreq(v); }},
    {24, CCfiltermixer, -99, 2, [] { return SX_GROUP->getFilterMixer(); }, [](float v) { updateFilterMixer(v); }},
    {25, CCfilterenv, -1, 1, [] { return SX_GROUP->getFilterEnvelope(); }, [](float v) { updateFilterEnv(v); }},
    {26, CCosclfoamt, 0, 1, [] { return SX_GROUP->getPitchLfoAmount(); }, [](float v) { updatePitchLFOAmt(v); }},
    {27, CCoscLfoRate, 0, 1000, [] { return SX_GROUP->getPitchLfoRate(); }, [](float v) { updatePitchLFORate(v); }},
    {28, CCoscLfoWaveform, 0, WAVEFORM_SAMPLE_HOLD, [] { return (float)SX_GROUP->getPitchLfoWaveform(); }, [](float v) { updatePitchLFOWaveform(v); }},
    {29, 0, 0, 1, [] { return (float)SX_GROUP->getPitchLfoRetrig(); }, [](float v) { updatePitchLFORetrig(v > 0); }},
    {30, 0, 0, 1, [] { return (float)SX_GROUP->getPitchLfoMidiClockSync(); }, [](float v) { updatePitchLFOMidiClkSync(v > 0); }},
    {31, CCfilterlforate, 0, 1000, [] { return SX_GROUP->getFilterLfoRate(); }, [](float v) { updateFilterLfoRate(v, ""); }},
    {32, 0, 0, 1, [] { return (float)SX_GROUP->getFilterLfoRetrig(); }, [](float v) { updateFilterLFORetrig(v > 0); }},
    {33, 0, 0, 1, [] { return (float)SX_GROUP->getFilterLfoMidiClockSync(); }, [](float v) { updateFilterLFOMidiClkSync(v > 0); }},
    {34, CCfilterlfoamt, 0, 1, [] { return SX_GROUP->getFilterLfoAmt(); }, [](float v) { updateFilterLfoAmt(v); }},
    {35, CCfilterlfowaveform, 0, WAVEFORM_SAMPLE_HOLD, [] { return (float)SX_GROUP->getFilterLfoWaveform(); }, [](float v) { updateFilterLFOWaveform(v); }},
    {36, CCfilterattack, 0, 20000, [] { return SX_GROUP->getFilterAttack(); }, [](float v) { updateFilterAttack(v); }},
    {37, CCfilterdecay, 0, 20000, [] { return SX_GROUP->getFilterDecay(); }, [](float v) { updateFilterDecay(v); }},
    {38, CCfiltersustain, 0, 1, [] { return SX_GROUP->getFilterSustain(); }, [](float v) { updateFilterSustain(v); }},
    {39, CCfilterrelease, 0, 20000, [] { return SX_GROUP->getFilterRelease(); }, [](float v) { updateFilterRelease(v); }},
    {40, CCampattack, 0, 20000, [] { return SX_GROUP->getAmpAttack(); }, [](float v) { updateAttack(v); }},
    {41, CCampdecay, 0, 20000, [] { return SX_GROUP->getAmpDecay(); }, [](float v) { updateDecay(v); }},
    {42, CCampsustain, 0, 1, [] { return SX_GROUP->getAmpSustain(); }, [](float v) { updateSustain(v); }},
    {43, CCamprelease, 0, 20000, [] { return SX_GROUP->getAmpRelease(); }, [](float v) { updateRelease(v); }},
    {44, CCfxamt, 0, 20, [] { return SX_GROUP->getEffectAmount(); }, [](float v) { updateEffectAmt(v); }},
    {45, CCfxmix, 0, 1, [] { return SX_GROUP->getEffectMix(); }, [](float v) { updateEffectMix(v); }},
    {46, CCpitchenv, -1, 1, [] { return SX_GROUP->getPitchEnvelope(); }, [](float v) { updatePitchEnv(v); }},
    {47, 0, 0, 4, [] { return (float)velocitySens; }, [](float v) { velocitySens = v; }},
    {48, CCdetune, 0, 127, [] { return (float)SX_GROUP->params().chordDetune; }, [](float v) { updateDetune(SX_GROUP->params().detune, v); }},
    {49, 0, 0, MONOPHONIC_LOWEST, [] { return (float)SX_GROUP->getMonophonicMode(); }, [](float v) { SX_GROUP->setMonophonic(v); }},
};
const uint8_t SYSEX_COUNT = sizeof(SYSEX_PARAMETERS) / sizeof(SYSEX_PARAMETERS[0]);

extern boolean patchRecallPending;
FLASHMEM void recallPatch(int patchNo);
FLASHMEM void setCurrentPatchData(String data[]);
FLASHMEM String getCurrentPatchData();
FLASHMEM float nearestLfoTempo(float cyclesPerBeat);

boolean sysexActive = false;       // An editor has said Hello
boolean sysexPatchChanged = false; // Set where the synth recalls, saves or initialises a patch
boolean sysexListChanged = false;  // Set where it saves or deletes one
float sysexTold[SYSEX_COUNT];      // The values the editor has

// Patch names being sent, from the first
boolean sysexNames = false;
int sysexNamesPos = 0;
int sysexNamesFirst = 0; // The list is turned as the encoder is: patch number at its start
int sysexNamesSize = 0;
elapsedMicros sysexNamesTimer;

// Builds and sends a message
class SysexMessage
{
public:
  explicit SysexMessage(SysexCommand command)
  {
    memcpy(data, SYSEX_HEADER, sizeof(SYSEX_HEADER));
    length = sizeof(SYSEX_HEADER);
    add(command);
  }
  void add(uint8_t b)
  {
    if (length < sizeof(data) - 1)
      data[length++] = b & 0x7F;
  }
  void addPlace(uint16_t place)
  {
    add(place >> 7);
    add(place);
  }
  void addText(const char *s)
  {
    for (; *s; s++)
      add(*s >= 0x20 && *s <= 0x7E ? *s : ' ');
  }
  void send()
  {
    data[length++] = 0xF7;
    usbMIDI.sendSysEx(length, data, true);
  }

private:
  uint8_t data[sizeof(SYSEX_HEADER) + 8 + SYSEX_TEXT_MAX];
  uint16_t length;
};

FLASHMEM void sysexResult(uint8_t command, SysexStatus status)
{
  SysexMessage m(SYSEX_RESULT);
  m.add(command);
  m.add(status);
  m.send();
}

FLASHMEM uint16_t sysexPlace()
{
  const uint32_t number = SX_GROUP->getPatchIndex(); // 0 if it isn't on the SD card
  return number >= 1 && number <= PATCHES_LIMIT ? number - 1 : SYSEX_NO_PLACE;
}

// A value as it's compared and sent. A synced rate is less than 0: -1 - its cycles per beat
float sysexValue(const SysexParameter &p)
{
  if (p.id == 27 && SX_GROUP->getPitchLfoMidiClockSync())
    return -1.0f - SX_GROUP->getPitchLfoBeats();
  if (p.id == 31 && SX_GROUP->getFilterLfoMidiClockSync())
    return -1.0f - SX_GROUP->getFilterLfoBeats();
  return p.get();
}

// The editor has, or is about to ask for, all the values as they are now
FLASHMEM void sysexToldAll()
{
  for (uint8_t i = 0; i < SYSEX_COUNT; i++)
    sysexTold[i] = sysexValue(SYSEX_PARAMETERS[i]);
}

FLASHMEM void sysexSendHello()
{
  SysexMessage m(SYSEX_HELLO_REPLY);
  m.add(SYSEX_PROTOCOL);
  m.add(SYSEX_IDS);
  m.addPlace(sysexPlace());
  m.add(cardStatus ? 1 : 0);
  m.addText(VERSION);
  m.send();
}

FLASHMEM void sysexSendPatch()
{
  patchName = SX_GROUP->getPatchName(); // getCurrentPatchData() uses it
  SysexMessage m(SYSEX_PATCH);
  m.addPlace(sysexPlace());
  m.addText(getCurrentPatchData().c_str());
  m.send();
  sysexToldAll();
}

FLASHMEM void sysexSendChange(uint8_t i)
{
  const SysexParameter &p = SYSEX_PARAMETERS[i];
  const float value = sysexTold[i] = sysexValue(p);
  const boolean synced = (p.id == 27 || p.id == 31) && value < 0;
  SysexMessage m(SYSEX_PARAMETER_CHANGED);
  m.add(p.id);
  if (synced)
    m.add('x');
  m.addText(String(synced ? -1.0f - value : value, 5).c_str());
  m.send();
}

// Valid for the parameter? Waveforms and the PWM rate have gaps in their range
FLASHMEM boolean sysexInRange(const SysexParameter &p, float v)
{
  if (!(v >= p.min && v <= p.max))
    return false;
  switch (p.id)
  {
  case 14:
  case 15:
    return v <= WAVEFORM_BANDLIMIT_PULSE || v == WAVEFORM_SILENT || v == WAVEFORM_PARABOLIC || v == WAVEFORM_HARMONIC;
  case 19:
    return v >= 0 || v == PWMRATE_PW_MODE || v == PWMRATE_SOURCE_FILTER_ENV;
  case 24:
    return v >= 0 || v == BANDPASS;
  }
  return true;
}

// A number and nothing else
FLASHMEM boolean sysexNumber(const char *s, float &value)
{
  char *end;
  value = strtof(s, &end);
  return end != s && *end == 0 && isfinite(value);
}

// The settings menu holds the value of the setting it's on, which could be one of these
FLASHMEM void sysexRefreshSettings()
{
  if (state == SETTINGSVALUE)
    return;
  settings::increment_setting();
  settings::decrement_setting();
}

FLASHMEM SysexStatus sysexSetParameter(uint8_t id, const char *text)
{
  uint8_t i = 0;
  while (i < SYSEX_COUNT && SYSEX_PARAMETERS[i].id != id)
    i++;
  if (i == SYSEX_COUNT)
    return SYSEX_OUT_OF_RANGE;
  const SysexParameter &p = SYSEX_PARAMETERS[i];
  const boolean beats = text[0] == 'x' && (id == 27 || id == 31);
  float value;
  if (!sysexNumber(beats ? text + 1 : text, value))
    return SYSEX_BAD_MESSAGE;
  if (beats)
  {
    if (!(value >= 0.01f && value <= 16.0f))
      return SYSEX_OUT_OF_RANGE;
    // As CCoscLfoRate and CCfilterlforate do when synced
    value = nearestLfoTempo(value);
    lfoTempoValue = value;
    if (id == 27)
    {
      SX_GROUP->setPitchLfoBeats(value);
      updatePitchLFORate(lfoSyncFreq * value);
    }
    else
    {
      SX_GROUP->setFilterLfoBeats(value);
      updateFilterLfoRate(lfoSyncFreq * value, "");
    }
  }
  else
  {
    if (!sysexInRange(p, value))
      return SYSEX_OUT_OF_RANGE;
    p.set(value);
  }
  if (p.control)
    pickupRearmCC(p.control); // The knob no longer matches
  pickupDirection = 0;
  sysexTold[i] = sysexValue(p);
  if (p.control == 0)
    sysexRefreshSettings();
  return SYSEX_OK;
}

// Pages where the patch list or a name is in use
FLASHMEM boolean sysexBusy()
{
  return state == SAVE || state == PATCHNAMING || state == DELETE || state == DELETEMSG || state == REINITIALISE;
}

// The text of a patch file. Nothing is changed unless all of it is valid
FLASHMEM SysexStatus sysexLoadPatch(char *text)
{
  String data[NO_OF_PARAMS];
  uint8_t fields = 0;
  for (char *field = text; field != nullptr;)
  {
    char *comma = strchr(field, ',');
    if (comma != nullptr)
      *comma = 0;
    if (fields == NO_OF_PARAMS || strlen(field) > SYSEX_FIELD_MAX)
      return SYSEX_BAD_MESSAGE;
    data[fields++] = field;
    field = comma != nullptr ? comma + 1 : nullptr;
  }
  if (fields < SYSEX_IDS)
    return SYSEX_BAD_MESSAGE;
  float value;
  for (uint8_t i = 1; i < fields; i++)
    if (!sysexNumber(data[i].c_str(), value))
      return SYSEX_BAD_MESSAGE;
  for (const SysexParameter &p : SYSEX_PARAMETERS)
    if (!sysexInRange(p, data[p.id].toFloat()))
      return SYSEX_OUT_OF_RANGE;
  if (sysexBusy())
    return SYSEX_BUSY;

  LockGuard lock(displayLock); // Don't render a half loaded patch
  patchRecallPending = false;  // It would replace this patch
  SX_GROUP->allNotesOff();
  SX_GROUP->closeEnvelopes();
  state = PATCH;
  const boolean wasChanged = sysexPatchChanged;
  setCurrentPatchData(data);
  sysexPatchChanged = wasChanged; // The editor has this patch
  updatePatch(data[0], 0);        // Not a patch on the SD card
  showPatchPage(F("Edit"), data[0]);
  state = PARAMETER;
  sysexRefreshSettings();
  sysexToldAll();
  return SYSEX_OK;
}

FLASHMEM boolean sysexPatchExists(int number, int *last = nullptr)
{
  boolean found = false;
  for (int i = 0; i < patches.size(); i++)
  {
    const int n = patches[i].patchNo;
    found = found || n == number;
    if (last != nullptr && n > *last)
      *last = n;
  }
  return found;
}

// As the Recall button does
FLASHMEM SysexStatus sysexRecall(int number)
{
  if (!cardStatus)
    return SYSEX_NO_CARD;
  if (sysexBusy())
    return SYSEX_BUSY;
  LockGuard lock(displayLock);
  if (!sysexPatchExists(number) || !SD.exists(String(number).c_str()))
    return SYSEX_BAD_PLACE;
  patchRecallPending = false;
  state = PATCH;
  patchNo = number;
  setPatchesOrdering(number);
  recallPatch(number);
  state = PARAMETER;
  sysexRefreshSettings();
  return SYSEX_OK;
}

// As the Save button does, but held notes carry on, and the SD card isn't read again
FLASHMEM SysexStatus sysexSave(int number, const char *name)
{
  if (!cardStatus)
    return SYSEX_NO_CARD;
  if (sysexBusy())
    return SYSEX_BUSY;
  LockGuard lock(displayLock); // The display renders from the patch list
  int last = 0;
  const boolean exists = sysexPatchExists(number, &last);
  if (number > PATCHES_LIMIT || (!exists && number != last + 1))
    return SYSEX_BAD_PLACE;

  patchRecallPending = false;
  patchName = name;
  if (!savePatch(String(number).c_str(), getCurrentPatchData()))
  {
    loadPatches(); // The old patch may have gone
    if (sysexPatchExists(patchNo))
      setPatchesOrdering(patchNo);
    sysexListChanged = true;
    return SYSEX_WRITE_FAILED;
  }
  for (int i = patches.size(); i > 0; i--)
  {
    PatchNoAndName p = patches.shift();
    if (p.patchNo == number)
      p.patchName = name;
    patches.push(p);
  }
  if (!exists)
  {
    patches.push(PatchNoAndName{number, name});
    sortPatches();
  }
  patchNo = number;
  setPatchesOrdering(number);
  updatePatch(name, number);
  if (state == RECALL)
    state = PARAMETER;
  return SYSEX_OK;
}

FLASHMEM void sysexStartNames()
{
  sysexNamesPos = 0;
  sysexNamesSize = patches.size();
  sysexNamesFirst = sysexNamesSize ? patches.first().patchNo : 0;
  sysexNames = true;
}

// The next name. Not all at once, so notes aren't held up
FLASHMEM void sysexServiceNames()
{
  if (sysexNamesTimer < 500)
    return;
  sysexNamesTimer = 0;
  if (patches.size() != sysexNamesSize || (sysexNamesSize && patches.first().patchNo != sysexNamesFirst))
    sysexStartNames(); // The list has been turned or changed
  if (sysexNamesPos < sysexNamesSize)
  {
    const PatchNoAndName p = patches[sysexNamesPos++];
    if (p.patchNo < 1 || p.patchNo > PATCHES_LIMIT)
      return; // Another file on the SD card
    SysexMessage m(SYSEX_NAME);
    m.addPlace(p.patchNo - 1);
    m.addText(p.patchName.c_str());
    m.send();
    return;
  }
  sysexNames = false;
  sysexResult(SYSEX_GET_NAMES, SYSEX_OK);
}

// Called from loop()
void sysexService()
{
  if (!sysexActive)
    return;
  if (sysexPatchChanged || sysexListChanged)
  {
    SysexMessage m(SYSEX_PATCH_CHANGED);
    m.addPlace(sysexPlace());
    m.add(sysexListChanged ? 1 : 0);
    m.send();
    sysexPatchChanged = sysexListChanged = false;
    sysexToldAll();
  }
  // One parameter each time. This finds changes from the panel, the settings menu and other MIDI inputs
  static uint8_t next = 0;
  if (sysexValue(SYSEX_PARAMETERS[next]) != sysexTold[next])
    sysexSendChange(next);
  if (++next >= SYSEX_COUNT)
    next = 0;
  if (sysexNames)
    sysexServiceNames();
}

FLASHMEM void sysexMessage(uint8_t command, uint8_t *data, unsigned int size)
{
  // data[size] is 0, so the text at the end of a message is a string
  SysexStatus status = SYSEX_BAD_MESSAGE;
  const int number = size >= 2 ? (data[0] << 7 | data[1]) + 1 : 0;
  switch (command)
  {
  case SYSEX_HELLO:
    if (!sysexActive)
      sysexToldAll();
    sysexActive = true;
    sysexSendHello();
    return;
  case SYSEX_GET_PATCH:
    sysexSendPatch();
    return;
  case SYSEX_SET_PARAMETER:
    if (size >= 2 && size <= 1 + SYSEX_FIELD_MAX)
      status = sysexSetParameter(data[0], (const char *)data + 1);
    if (status == SYSEX_OK)
      return; // Only a failure has a result
    break;
  case SYSEX_LOAD_PATCH:
    status = sysexLoadPatch((char *)data);
    break;
  case SYSEX_SAVE:
    if (size >= 3 && size <= 2 + SYSEX_FIELD_MAX && strchr((char *)data + 2, ',') == nullptr)
      status = sysexSave(number, (const char *)data + 2);
    break;
  case SYSEX_GET_NAMES:
    if (cardStatus && !sysexBusy())
    {
      sysexStartNames();
      return; // The result follows the names
    }
    status = cardStatus ? SYSEX_BUSY : SYSEX_NO_CARD;
    break;
  case SYSEX_RECALL:
    if (size == 2)
      status = sysexRecall(number);
    break;
  }
  sysexResult(command, status);
}

// Handler for usbMIDI. A patch can be longer than its buffer, and then comes in parts
FLASHMEM void sysexReceived(const uint8_t *part, uint16_t length, bool last)
{
  static uint8_t message[sizeof(SYSEX_HEADER) + 2 + SYSEX_TEXT_MAX];
  static unsigned int size = 0;
  static boolean valid = true;
  for (uint16_t i = 0; i < length; i++)
  {
    // After F0, only F7 at the end is over 7F. 0 would end the text, but can be in a place
    const boolean end = last && i == length - 1;
    if (size == sizeof(message) || (size > 0 && !end && part[i] > 0x7F))
      valid = false;
    else
      message[size++] = part[i];
  }
  if (!last)
    return;
  const unsigned int total = size;
  const boolean ok = valid && total >= sizeof(SYSEX_HEADER) + 2 && message[total - 1] == 0xF7;
  size = 0;
  valid = true;
  if (!ok || midiDiscard || memcmp(message, SYSEX_HEADER, sizeof(SYSEX_HEADER)) != 0)
    return; // Damaged, for something else, or Panic is flushing the MIDI inputs
  message[total - 1] = 0;
  sysexMessage(message[sizeof(SYSEX_HEADER)], message + sizeof(SYSEX_HEADER) + 1, total - sizeof(SYSEX_HEADER) - 2);
}

#endif
