# PAPAGEI's entry for the homepage's tools/manuals/content.py (the live copy is there).
# ========================================================================================================== PAPAGEI ===
M['papagei'] = manual('papagei', 'PAPAGEI',
    'A monophonic synth in the spirit of the PPG 1002 Mk2: two oscillators, a square sub, noise or ring modulation, a 24 dB low-pass, two very simple envelopes and a source switch on every module, so that nearly everything can move everything.',
    'Hi. I\'m <b>P0TI</b>. This one is mono and it comes with a parrot. The parrot repeats everything. So do I, by now.',
    [{'no': 'STEP 1', 'title': 'Load it', 'text': 'Put PAPAGEI on an instrument track. It\'s under the maker <b>swtdr34mz</b>.'},
     {'no': 'STEP 2', 'title': 'Play a key', 'text': 'Pick <b>SIG Papageno</b> at the top and play one note at a time. More fingers won\'t help. It has one voice.'},
     {'no': 'STEP 3', 'title': 'Turn an ATTENUATOR', 'text': 'Every ATTENUATOR has a silver switch under it. The switch says <b>what</b> moves the module, the knob says <b>how much</b>. That\'s the whole trick.'}],
    [S('PANEL', 'The top edge', 'blue', 'top', 'Programs on the left, emergencies on the right.', [
        ['PROGRAM', 'The programs. Also shows what you just turned.'], ['PROGRAM BACK, PROGRAM NEXT', 'The program before; the next one.'], ['SAVE', 'Keeps the sound as a program of your own.'],
        ['PANIC', 'Everything off, at once.'], ['PHONE', 'Your phone as a remote: scan the code.']]),
     S('MODULATION OSCILLATOR', 'Modulation oscillator', 'cyan', 'mod', 'The slow one. It makes a triangle and a pulse at the same time, and both go everywhere.', [
        ['MOD OSC FREQUENCY', 'From one swing in twenty seconds to a growl. With SYNC in notes.'], ['MOD OSC PULSEWIDTH', 'How long the pulse stays up.'],
        ['MOD OSC ON', 'Off: it stands still and moves nothing.'], ['MOD OSC SYNC', 'In time with the song. Every new note starts it over, a bound one with LEGATO doesn\'t.']]),
     S('OSCILLATOR CONTROLLER', 'Oscillator controller', 'orange', 'ctrl', 'What it does, it does to both oscillators.', [
        ['TUNE', 'Up to two semitones either way.'], ['GLIDE', 'Slides from note to note, fast at first, then slower, like a capacitor does.'], ['OSC MODULATION', 'Vibrato from the triangle.'],
        ['OSC ATTENUATOR', 'How far the source under it bends both oscillators.'], ['OSC SOURCE', 'What bends them: the pulse, noise, the envelope or the audio/sub oscillator.']]),
     S('AUDIO OSCILLATOR', 'Audio oscillator', 'red', 'audio', 'The first oscillator. It always follows the keys.', [
        ['AUDIO OSC OCTAVE', 'Five octaves. +2 is where you play.'], ['AUDIO OSC WAVEFORM', 'Triangle on the left, saw on the right, everything between.'],
        ['AUDIO OSC ATTENUATOR', 'How far its own source bends it.'], ['AUDIO OSC SOURCE', 'The triangle, the audio/sub oscillator (FM), the envelope or noise.']]),
     S('AUDIO/SUBAUDIO OSCILLATOR', 'Audio/subaudio oscillator', 'red', 'sub', 'The second oscillator, or a second modulator, depending on the first switch.', [
        ['SUB OSC OCTAVE', 'On SUB it swings slowly: use it as a source, not as a tone.'], ['SUB OSC PITCH', 'Fine in the middle, ten semitones at the ends. On SUB: its speed.'],
        ['SUB OSC WAVEFORM MIX', 'Left: a square an octave below. Right: the wave itself. Middle: both.'], ['OSC SYNC', 'It starts over whenever the audio oscillator does. Then turn PITCH.'],
        ['SUB OSC WAVE', 'Up: square. Down: saw.'], ['SUB OSC ENVELOPE', 'The envelope pushes its pitch up two octaves. With SYNC: that sound.'], ['SUB OSC KEY CV', 'Off: it stays on one pitch, whatever you play.']]),
     S('AUDIO MIXER', 'Audio mixer', 'yellow', 'mixer', 'What goes into the filter. Turned up, it leans on it.', [
        ['AUDIO OSC LEVEL, SUB OSC LEVEL', 'The first oscillator; the second.'], ['NOISE LEVEL', 'Noise, or the ring modulation: the switch below decides.'], ['RING MOD', 'Up: both oscillators multiplied. Bells and scrap metal.']]),
     S('VOLTAGE CONTR. FILTER', 'Filter', 'green', 'filter', '24 dB low-pass.', [
        ['CUTOFF FREQUENCY', 'Dark on the left, bright on the right.'], ['RESONANCE', 'On the right it sings by itself.']]),
     S('FILTER CONTROLLER', 'Filter controller', 'green', 'fctrl', 'Everything that opens the filter for you.', [
        ['FILTER ENVELOPE AMOUNT', 'How far the envelope opens it.'], ['FILTER MODULATION', 'The mod oscillator\'s triangle on the cutoff.'], ['FILTER KEY CV', 'Higher keys open it: one octave for an octave.'],
        ['FILTER VELOCITY CV', 'Hit harder, it opens further.'], ['FILTER ATTENUATOR', 'How far the source under it moves the cutoff.'], ['FILTER SOURCE', 'The pulse, either oscillator at full speed, or noise.']]),
     S('ENVELOPE GENERATOR', 'Envelope', 'yellow', 'env', 'Up and down. In 1975 that was enough.', [
        ['ATTACK TIME', 'How long up.'], ['KIND OF ENVELOPE', 'Left: up and straight down again. Right: it stays up while the key is held.'], ['DECAY TIME', 'How long down.'],
        ['TRIGGER INPUT', 'What starts it: the key, the mod oscillator, the audio/sub oscillator, or nothing at all.']]),
     S('VOLTAGE CONTR. AMPLIFIER', 'Amplifier', 'red', 'vca', 'The way out, with a little envelope of its own.', [
        ['VCA DECAY TIME', 'How long it rings after the key.'], ['VELOCITY AMOUNT', 'Hit harder, louder.'], ['OUTPUT LEVEL', 'The volume.'],
        ['VCA CONTROL INPUT', 'What opens it: the key, the envelope, the pulse (chopped) or the triangle (tremolo).'], ['VCA SIGNAL INPUT', 'What goes through: the filter, or a source that skips it.']]),
     S('ECHO AND HALL', 'Echo and hall', 'blue', 'fx', 'Not on the original. You\'re welcome.', [
        ['ECHO MIX', 'How much echo.'], ['ECHO TIME', 'From a slap to over a second; the right side comes a little earlier.'], ['ECHO REPEATS', 'How often. Each one darker.'], ['HALL MIX', 'How much room.'], ['HALL SIZE', 'From half a second to eight.']]),
     S('PLAYING AND OUTPUT II', 'Playing and output II', 'purple', 'play', 'How the one voice behaves, and a second way out.', [
        ['PITCH BEND RANGE', 'The wheel\'s reach in semitones.'], ['HOLD', 'The note stays after you let go, until the next one or until the song stops.'], ['LEGATO', 'Bound notes don\'t fire the envelopes again.'],
        ['VCM', 'How far this one strays from a perfect one. 0: not at all.'], ['OUTPUT II LEVEL', 'A second path past the filter, driven, mixed in. Weight for a closed bass.'], ['OUTPUT II SOURCE', 'What goes that way. VCA: the finished sound once more, with drive.'],
        ['FINISH', 'The console at the end: a little weight, a little less edge.']])],
    [PHONE, SIZE, {'icon': 'hand', 'title': 'MIDI learn', 'text': 'Right-click any control. Mod wheel: vibrato. Aftertouch opens the filter.'}],
    [LOUD, {'icon': 'hand', 'title': 'No sound?', 'text': 'CONTROL INPUT on ENVEL. and TRIGGER INPUT on OFF: nothing opens the amplifier. That\'s not a bug, that\'s a patch.'}, LOST, SAVEIT],
    [{'summary': 'What can move what', 'rows': [['Both oscillators', 'Triangle, pulse, noise, envelope, audio/sub oscillator'], ['Audio oscillator', 'Triangle, audio/sub oscillator, envelope, noise'], ['Filter', 'Envelope, triangle, pulse, both oscillators, noise, key, velocity'],
        ['Envelope\'s start', 'Key, mod oscillator, audio/sub oscillator'], ['Amplifier', 'Key, envelope, pulse, triangle, velocity']]}],
    env='ad', sec_text='Twelve modules, from the left to the right, the way the signal goes.',
    disclaimer='PAPAGEI by swtdr34mz. Unofficial and independent - not affiliated with or endorsed by PPG or its owners.')
