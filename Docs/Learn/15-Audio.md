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

## Related

- [Components](../Reference/Components.md): every audio component field.
