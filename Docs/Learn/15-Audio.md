# Audio
<!-- icon: audio | summary: Audio Sources and the Listener, 3D sound, the Audio Mixer, music playlists / layers / interactive music, one-shots and the audio script API. -->

## Sounds

Drop `.wav`, `.ogg`, `.mp3` or `.flac` files into the Content Browser. Drag a sound into the Scene view or onto an object to give
it an **Audio Source**.

## Components

| Component | Use |
|-----------|-----|
| Audio Source | Plays a clip: Clip, Play On Awake, Loop, Mute, Volume, Pitch, Pan, Min / Max Distance (3D fall-off), Output (mixer group) |
| Audio Listener | The "ears", usually on the camera; 3D sounds are heard relative to it |
| Audio Reverb Zone | Reverb inside an area (GameObject > Audio > Audio Reverb Zone) |
| Sound Occlusion | Muffles the source when a collider blocks the line to the listener |
| Sound Concurrency | Limits how many sources of the same group play at once |
| Sound Settings | Binds Sound Attenuation, Sound Class, Sound Concurrency and Reverb Effect assets to the source |
| MetaSound Source | Plays a MetaSound graph: sound generated live from oscillators, envelopes, filters and delays |
| Audio Low Pass / High Pass / Echo / Reverb / Chorus / Distortion Filter | Effects on this object's Audio Source, like Unity's audio filters |

## Audio assets (Content Browser > Create > Audio)

| Asset | What it is |
|-------|------------|
| Audio Mixer | Groups (Music, SFX ...), effects and snapshots; Audio Sources output to its groups |
| Audio Random Container | Plays a random, shuffled or sequential clip from a list with volume / pitch variation; used like a clip |
| Audio Stream Playlist | Tracks one after another (or shuffled) with a fade between them, looping |
| Audio Stream Synchronized | Layers that play exactly together; scripts change each layer's volume |
| Audio Stream Interactive | Music clips with a transition table (next beat / bar / end, fades) |

## The Audio Mixer window

**Window > Audio > Audio Mixer** (or the ribbon's **Mixer**) shows the mixer's groups as channel strips:

- **Volume** fader with a meter (Peak / RMS, CLIPPED when the signal is too loud), **Pan**, **Mute** (M), **Solo** (S) and
  **Bypass** (B) of the group's effects;
- **New Group** and child groups (a group outputs to its parent, up to **Master**); Move Up / Move Down, Color, rename with Enter;
- **Effects** on each group, and **Ducking (Side-chain)**: pick a Source group; while it is louder than the Threshold this group is
  lowered (Attack, Release), e.g. the music under the dialogue;
- **Snapshots**: capture the current fader levels, overwrite a snapshot with the current state, and blend to it with a
  Transition time (scripts: `AudioApplySnapshot`).

## Scripting

```
AudioPlayOneShot("Assets/Audio/jump.wav");                 // a sound once, overlapping allowed
AudioPlayOneShotAt("Assets/Audio/hit.wav", x, y, z);       // a 3D one-shot at a position
AudioSetGroupVolume("Music", 0.5);                          // settings menus
AudioApplySnapshot("Paused", 0.5);                          // blend the mixer to a snapshot
```

| Function | What it does |
|----------|--------------|
| `AudioPlay() / AudioStop() / AudioIsPlaying()` | This object's Audio Source |
| `AudioSetVolume(volume) / AudioSetPitch(pitch)` | Volume 0..1, pitch 1 = normal |
| `AudioPlayEntity / AudioStopEntity / AudioSetEntityVolume(target, ...)` | Another object's source (music, ambience) |
| `AudioPlayOneShot(path, volume, pitch, pan, group)` | Returns a handle; `AudioStopOneShot(handle)`, `AudioStopAllOneShots()` |
| `AudioSetGroupVolume / AudioSetGroupMute(group, ...)` | Mixer groups |
| `MusicSwitchToClip([target,] clip)` | Interactive music: switch clip following the transition table |
| `MusicSetLayerVolume([target,] layer, volumeDb)` | Synchronized music: bring a layer in or out |
| `SoundMixPush / SoundMixPop(path)` | Sound Mix assets |
| `DialoguePlay(path)` | A Dialogue Wave with its subtitle |

The full list: [Scripting API](../Reference/ScriptingAPI.md#audio).

## Project Settings > Audio

| Setting | What it does |
|---------|--------------|
| Global Volume | The volume of every sound of the game |
| Doppler Factor | How strongly moving sources change pitch (0 = no Doppler effect) |
| Volume Rolloff Scale | Scales how fast 3D sounds get quieter with distance |
| Disable Audio | Turns the audio of the game off |

## Fields and defaults

Every field of these components with the value a new component starts with.

### Audio Source

| Field | Default |
|-------|---------|
| Clip | none |
| Play On Awake | false |
| Loop | false |
| Mute | false |
| Volume | 1 |
| Pitch | 1 |
| Pan | 0 |
| 3D | true |
| Min Distance | 1 |
| Max Distance | 100 |
| Output | Master |

### Audio Listener

| Field | Default |
|-------|---------|
| Active | true |

### Sound Settings

Binds sound assets to this Audio Source: Sound Attenuation, Sound Class, Sound Concurrency and Reverb Effect.

| Field | Default |
|-------|---------|
| Attenuation | none |
| Sound Class | none |
| Concurrency | none |
| Reverb Effect | none |
| Gain | 1 |
| Pitch | 1 |

### Sound Concurrency

Limits how many Audio Sources of the same group play at once (Unreal Sound Concurrency).

| Field | Default | Meaning |
|-------|---------|---------|
| Group | Default |  |
| Max Count | 4 |  |
| Resolution Rule | Stop Oldest | Options: Stop Oldest, Stop Farthest, Stop Quietest, Prevent New. |
| Voices Stopped | 0 |  |

### Sound Occlusion

Muffles this Audio Source when a collider blocks the line between the listener and the source (Unreal attenuation occlusion).

| Field | Default | Meaning |
|-------|---------|---------|
| Enabled | true |  |
| Occluded Volume | 0.3 | Volume multiplier when fully occluded |
| Interpolation Time | 0.15 |  |
| Trace Interval | 0.05 |  |
| Occlusion | 0 |  |
| Occluded | false |  |
| Gain | 1 |  |

### All Audio functions

| Function | Description |
|---|---|
| `AudioApplySnapshot("Paused", seconds = 0.5)` | Blends the mixer to a saved snapshot. |
| `AudioGetGroupVolume("Music") -> float` | Mixer group volume (linear). |
| `AudioGetMasterVolume() -> float` | Volume of everything (0-1). |
| `AudioGetOcclusion(target = self) -> float` | Smoothed occlusion (0 = clear line to the listener, 1 = blocked) of a Sound Occlusion source. |
| `AudioGetVolume() -> float` | Volume of this entity's Audio Source. |
| `AudioIsOccluded(target = self) -> bool` | Whether the last occlusion trace hit a collider. |
| `AudioIsOneShotPlaying(handle) -> bool` | True while the one-shot is still playing. |
| `AudioIsPlaying() -> bool` | Whether the source is playing. |
| `AudioPause()` | Pauses this entity's Audio Source. |
| `AudioPlay()` | Plays this entity's Audio Source. |
| `AudioPlayEntity(target) -> bool` | Plays another entity's Audio Source (music / ambience objects). |
| `AudioPlayOneShot("Assets/Audio/jump.wav", volume = 1, pitch = 1, pan = 0, group = "SFX") -> handle` | Plays a sound once (overlapping allowed) through a mixer group; freed when finished. |
| `AudioPlayOneShotAt(path, x, y, z, volume = 1, pitch = 1, group = "SFX") -> handle` | 3D one-shot at a world position (fades with distance from the listener). |
| `AudioSetEntityPitch(target, pitch) -> bool` | Pitch of another entity's Audio Source. |
| `AudioSetEntityVolume(target, volume) -> bool` | Volume of another entity's Audio Source (fades, ducking). |
| `AudioSetGroupMute("SFX", muted)` | Mutes / unmutes a mixer group. |
| `AudioSetGroupVolume("Music", volume)` | Mixer group volume (linear, 1 = 0 dB) for settings menus; restored when play stops. |
| `AudioSetLoop(loop)` | Switches looping of this entity's Audio Source on or off. |
| `AudioSetMasterVolume(volume)` | Volume of everything (0-1). |
| `AudioSetPitch(pitch)` | 1 = normal speed. |
| `AudioSetVolume(volume)` | 0..1 |
| `AudioStop()` | Stops this entity's Audio Source. |
| `AudioStopAllOneShots()` | Stops every one-shot. |
| `AudioStopEntity(target) -> bool` | Stops another entity's Audio Source. |
| `AudioStopOneShot(handle)` | Stops a one-shot early. |
| `DialoguePlay("Assets/X.cqdialogue", volume = 1) -> bool` | Plays a Dialogue Wave with its subtitle. |
| `MusicGetCurrentClip([target]) -> string` | Name of the interactive music clip playing now (a playlist returns the track index). |
| `MusicGetPosition([target]) -> float` | Playback position (s) in the clip or track playing now. |
| `MusicSetLayerVolume([target,] layer, volumeDb) -> bool` | Audio Stream Synchronized: volume of one layer (smoothly), e.g. bring in the drums when combat starts. |
| `MusicSwitchToClip([target,] clip) -> bool` | Audio Stream Interactive: switches to a clip by name or index, following the transition table (immediately, next beat, next bar or at the end, with fades, filler and hold). |
| `SoundMixPop("Assets/X.cqsoundmix") -> bool` | Fades a Sound Mix out. |
| `SoundMixPush("Assets/X.cqsoundmix") -> bool` | Activates a Sound Mix. |


## Related

- [Components](../Reference/Components.md): every audio component field.
