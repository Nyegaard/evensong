# Evensong

**A choir you can type to, for Windows and Mac. There are no recordings in it: every voice is a pair of vocal folds and a mouth, worked out while you play.**

![Evensong's window: eight singers in masks in front of church windows, the words they sing, and a mouth to drag](docs/evensong.png)

Eight singers in masks share the chord you play and sing your words, one syllable for every key. They can whisper, sing, belt, growl, scream
and slide between all of it.

**[Hear it](https://nyegaard.github.io/evensong/)** · **[Download](https://github.com/Nyegaard/evensong/releases)**

This is an early version. On Windows it has been used in FL Studio; the Mac version is built and checked by a machine and nobody has tried it on a
real Mac yet. If you try it, please [say how it went](https://github.com/Nyegaard/evensong/issues).

## What you need

- Windows 10 or 11, 64-bit, or macOS 11 or newer (Apple's own processors and Intel)
- a music program that takes VST3 instruments, or Audio Units on a Mac. Or none: the program in the download plays by itself

The files aren't signed, so Windows and macOS ask before they let them in. **READ ME FIRST.txt** in the download says what to do.

## Try this first

- Press **Play** and step through the sounds. The mouths you see are the mouths you hear.
- Pick **Evensong**, hold a chord, change it. Each singer slides to the nearest new note. Push the **mod wheel** up.
- Click in the words and type something of your own. The tiles show how it will be sung; click one to start from there. A word comes out
  wrong, or it's somebody's name? Right-click its tile, **Say it another way**, and type how it sounds.
- Pick **Vocal Chops**, hold a chord, and press **New rhythm** on the Chant page until a rhythm makes you nod.
- Pick **Talking Bass**, play something low, and drag in **The mouth**.
- **Conjure** makes a new sound, words and all. Switch on **Keep words** first if you like the ones you have.
- Drag **Audio** or **MIDI** from the top bar into your song: the last thing they sang.

## What you can turn

| | |
|---|---|
| **Words** | English by its own spelling rules, or **As spelled** for Latin, Norwegian and anything else that says what it writes. `-` holds the vowel over another note, `let-ters` puts the cuts where you want them, `[b uh] [t s]` are bare mouth sounds. |
| **Say it another way** | Right-click a tile and type how the word sounds, `nite` or `[n ay t]`, with **Hear it** to try. It is kept for that word, in this project and in new ones. The words with a sound of your own are blue. The list is a plain text file, `Evensong words.txt` in `%APPDATA%\Portamancer family`, or `~/Library/Application Support/Portamancer family` on a Mac. |
| **Follow song** | They remember which syllable they sang where in the song. Start in the middle, or let a part go round, and the right words come. Take a note out or put one in, play it once, and everything after it has moved up. On in a new Evensong, off in projects from before it existed. |
| **Marks** | Right-click a tile and tie it to a bar: from there in the song on, they start at that syllable, verse and all. The bar is on the tile. |
| **Keep words** | Other sounds, your own sounds and Conjure leave your text alone. The rhythm of the chant still belongs to the sound. |
| **Effort** | From whisper to scream. It isn't volume: the folds close faster and stay open for less of every swing, the breath changes, the jaw drops. |
| **Chest** | Where the voice sits. Down is a light head voice, up is a firm chest voice with more body under the note, just as loud all the way. In the middle they do what singers do by themselves: the women go over to their chest voice when they sing out. |
| **The mouth** | Tongue left and right, jaw up and down. Drag to take over from the words, or turn up **Lead the mouth** and automate it. |
| **Choir** | They share the chord, all sing every key, or all sing one line. **Behind each mask** puts up to four people on every part, each with a throat, a pitch and a timing of their own. |
| **Loose** | How human they are. Whoever stands behind a mask is the same person every time, with a pace, a vibrato and a mouth of their own, and some habit of being early or late. They open up on a note instead of switching on, swell, slide a little past the next note and come back, and move closer together while they hold it. At 0% they are a machine. |
| **Chant** | A step lane that sings the chord in rhythm, with holds, repeats and other notes of the scale. |
| **Verses A to D** | Four sets of words and steps. Switch with the lowest C, C#, D and D#. |
| **Singers** | Drag them around the stage. Each has a part (the note, thirds, fifths, octaves, a drone), a size, a distance and a delay. **S** and **M** under their name are solo and mute, at once and in the middle of a note; both can be automated. |
| **Overtone** | Throat singing: a drone, and a whistle above it that you play with the mouth. |
| **Sing ahead** | Starts the consonants early and gives them the time real singers do, so the vowel lands on the beat and words flow. Costs 0.32 s of delay, which the host makes up for. |
| **Places** | Booth, living room, chapel, cathedral, cistern and nowhere, with an octave shimmer if you want it. |

49 sounds. Press **Play** on **Sanctus** for eight slow chords in old church Latin, or on **Carol of the Bells** for Christmas. Yours are saved in Documents/Portamancer family/Evensong presets. Play never ends up in an export.

Good to know:

- Words are clearest low and calm. High, loud notes blur them, as they do for real sopranos. **th** is the hardest one to catch, a **z** can
  pass for an **s**, and a **p** at the end of a word for a **b**. **Diction** makes the consonants louder.
- Solo and mute are about what you hear. A silent singer goes on singing, and MIDI out still sends their notes.
- **Follow song** learns while the song plays, so play a part through once. **Words start over: Never** on the Chant page beats it.
- It can sing 72 voices at once. If a big chord needs more, the ones fading out make room, and that chord starts 8 ms later.
- The picture needs OpenGL 3.2. Without it the sound still works.

## Into your song

The two handles in the top bar give you the last thing they sang (or, if you pressed Play, the phrase it played), sung once more where you
can't hear it. **Audio** is a 24-bit file: click it to choose between a take with the room ringing out, a loop of whole bars with the ring
folded under its beginning, and every singer in a file of their own. **MIDI** is every note they sang, everybody's part, in whole bars.
The files stay in `Documents/Portamancer family/Evensong sounds/Dragged`, because your song needs them there.

## MIDI

The **MIDI** page, with three little lights at the bottom right that show what comes in and goes out.

- **Notes in** are sung. Drums on channel 16 (only a kick and a snare) or 10 (a whole kit) are not: they nod to
  the kick and turn on the snare.
- **Drums in** can also make held notes sing the next syllable on every hit. While the chant is on it keeps its own rhythm.
- **Duck** makes the choir and its room step aside for every kick.
- **MIDI out** sends the notes they really sing, with their parts and the chant in them: all on channel 1, or a channel for each singer.
- In FL: a plugin's output port must match the next one's input port. Evensong's own input and output need different numbers,
  or it hears itself.
- With **Sing ahead** on, the notes that go out may come 0.32 s late in the other instrument; switch it off if they do.

## Building it

You need CMake 3.22 and Visual Studio 2022 or its Build Tools with C++, or Xcode on a Mac. JUCE 8 is downloaded for you.

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel --target Evensong_VST3 Evensong_Standalone RenderTest ShotTest HostTest
```

On a Mac:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel --target Evensong_VST3 Evensong_AU Evensong_Standalone RenderTest ShotTest HostTest
```

The plugin ends up in `build/Evensong_artefacts/Release`. GitHub builds and checks every change too, and keeps the files under
[Actions](https://github.com/Nyegaard/evensong/actions).

| Folder | What is in it |
|---|---|
| `Source` | the plugin. `Folds.h` is the vocal folds, `Tract.h` the mouth, `Movement.h` how a note begins, moves and ends, `Diction.h` the consonants, `People.h` who is who, `Phones.cpp` how words are read |
| `Tools` | the checks, below |
| `demos` | the scores of the samples on the page, and what plays them |

- `RenderTest <part> [<folder>]`: the engine by itself. Parts: words, corners, sing, vowels, pitch, bodies, balance, clicks, stepping, endings, chest, steal, speed,
  swaps, changing, rates, chant, breath, ahead, hands, room. `levels Source` measures every sound and writes `Levels.h`: **run it after any change to the engine or a
  preset**, build, then `sounds <folder>` checks them all at -18 LUFS. `say <folder> "words" note body` sings one phrase to a file.
- `ShotTest <part> <folder>`: the real plugin and its window with a pretend host and mouse. It writes nothing outside that folder. Parts: playing, saving, song, take,
  window, without (no graphics card), carol, midi, pictures, faces, screen, demos. `score <folder> <wav> <score>` plays a score from `demos`.
- `HostTest <Evensong.vst3>`: the finished file, loaded as a music program does it.

## Licence and thanks

Free software: the [GNU AGPL, version 3 or later](LICENSE), as is the open-source edition of [JUCE](https://juce.com), which it is built on.
The music you make with it is yours.

Many of the numbers behind the voices were measured from what other people sang, spoke and gave away: VocalSet, Annotated-VocalSet, the Larynx Microphone
Singer-Songwriter Dataset and the Dresden Vocal Tract Dataset. [NOTICE](NOTICE.md) says whose work is in it.

There is a choir that does it the other way round, by simulating the air in two scanned throats on the graphics card: [Throng](https://github.com/Nyegaard/throng).

Made by Nyegaard, who listened and chose, and Claude, an AI by Anthropic, which wrote the code and can't hear.
