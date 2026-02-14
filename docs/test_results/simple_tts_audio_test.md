PS C:\\Users\\conbe\\DevProjects\\repos\\JesterVoiceControlSystem\\out\\build\\x64-debug\\bin> ./test\_text\_mode.exe

ΓòöΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòù

Γòæ     Text-Mode Piper TTS Test                Γòæ

ΓòÜΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓò¥



\[TEST 1] Initialize Piper Engine

\[PiperTTS] Constructor called

\[PiperTTS] Initializing with model directory: ../../../../data/voices/

\[PiperTTS] ONNX Runtime environment created

\[PiperTTS] Initialized successfully

&nbsp; Γ£ô Initialized



\[TEST 2] Load Voice

\[PiperTTS] Loading voice: en\_US-joe-medium from ../../../../data/voices/en\_US-joe-medium.onnx

\[PiperTTS] Creating ONNX session...

\[PiperTTS] ONNX session created successfully

\[PiperTTS] Model has 3 input(s) and 1 output(s)

\[PiperTTS] Input names: input input\_lengths scales

\[PiperTTS] Output names: output

\[PiperTTS] Loading config from: ../../../../data/voices/en\_US-joe-medium.onnx.json

\[PiperTTS] Sample rate: 22050

\[PiperTTS] Inference params: noise\_scale=0.667, length\_scale=1, noise\_w=0.8

\[PiperTTS] Loaded 151 phoneme mappings

\[PiperTTS] Special IDs: pad=0, bos=1, eos=2, space=3

\[PiperTTS] Voice 'en\_US-joe-medium' loaded successfully

\[PiperTTS] Default voice set to: en\_US-joe-medium

&nbsp; Γ£ô Voice loaded



\[TEST 3] Synthesize Simple Text

\[PiperTTS] Synthesizing: "hello"

\[PiperTTS] Converting text to tokens (text-mode): "hello"

\[PiperTTS] Normalized: "hello"

\[PiperTTS] Converting text to token IDs:

\[PiperTTS] Input: "hello"

\[PiperTTS]   'h' ΓåÆ 20

\[PiperTTS]   'e' ΓåÆ 18

\[PiperTTS]   'l' ΓåÆ 24

\[PiperTTS]   'l' ΓåÆ 24

\[PiperTTS]   'o' ΓåÆ 27

\[PiperTTS] Generated 7 token IDs

\[PiperTTS] Token IDs: 7 tokens

\[PiperTTS] Converting 7 phonemes to audio

\[PiperTTS] Phoneme IDs: 1 20 18 24 24 27 2

\[PiperTTS] Model requires 3 input(s)

\[PiperTTS] Preparing input 0: input \[-1, -1]

\[PiperTTS] Preparing input 1: input\_lengths \[-1]

\[PiperTTS] Preparing input 2: scales \[3]

\[PiperTTS] Output 0: output

\[PiperTTS] Running ONNX inference with 3 inputs...

\[PiperTTS] Inference complete, extracting audio...

\[PiperTTS] Output shape: \[1, 1, 1, 5120]

\[PiperTTS] Total audio samples: 5120

\[PiperTTS] Audio range: \[-0.235147, 0.0980792]

\[PiperTTS] Audio generation successful!

\[PiperTTS] Synthesis complete in 15ms

&nbsp; Audio samples: 5120

&nbsp; Duration: 0.2322s

&nbsp; Γ£ô Simple text works



\[TEST 4] Synthesize Text with Punctuation

\[PiperTTS] Synthesizing: "Hello, world! How are you?"

\[PiperTTS] Converting text to tokens (text-mode): "Hello, world! How are you?"

\[PiperTTS] Normalized: "hello, world! how are you?"

\[PiperTTS] Converting text to token IDs:

\[PiperTTS] Input: "hello, world! how are you?"

\[PiperTTS]   'h' ΓåÆ 20

\[PiperTTS]   'e' ΓåÆ 18

\[PiperTTS]   'l' ΓåÆ 24

\[PiperTTS]   'l' ΓåÆ 24

\[PiperTTS]   'o' ΓåÆ 27

\[PiperTTS]   ',' ΓåÆ 8

\[PiperTTS]   ' ' ΓåÆ 3

\[PiperTTS]   'w' ΓåÆ 35

\[PiperTTS]   'o' ΓåÆ 27

\[PiperTTS]   'r' ΓåÆ 30

\[PiperTTS]   'l' ΓåÆ 24

\[PiperTTS]   'd' ΓåÆ 17

\[PiperTTS]   '!' ΓåÆ 4

\[PiperTTS]   ' ' ΓåÆ 3

\[PiperTTS]   'h' ΓåÆ 20

\[PiperTTS]   'o' ΓåÆ 27

\[PiperTTS]   'w' ΓåÆ 35

\[PiperTTS]   ' ' ΓåÆ 3

\[PiperTTS]   'a' ΓåÆ 14

\[PiperTTS]   'r' ΓåÆ 30

\[PiperTTS] Generated 28 token IDs

\[PiperTTS] Token IDs: 28 tokens

\[PiperTTS] Converting 28 phonemes to audio

\[PiperTTS] Phoneme IDs: 1 20 18 24 24 27 8 3 35 27 ...

\[PiperTTS] Model requires 3 input(s)

\[PiperTTS] Preparing input 0: input \[-1, -1]

\[PiperTTS] Preparing input 1: input\_lengths \[-1]

\[PiperTTS] Preparing input 2: scales \[3]

\[PiperTTS] Output 0: output

\[PiperTTS] Running ONNX inference with 3 inputs...

\[PiperTTS] Inference complete, extracting audio...

\[PiperTTS] Output shape: \[1, 1, 1, 18944]

\[PiperTTS] Total audio samples: 18944

\[PiperTTS] Audio range: \[-0.317123, 0.267606]

\[PiperTTS] Audio generation successful!

\[PiperTTS] Synthesis complete in 37ms

&nbsp; Audio samples: 18944

&nbsp; Γ£ô Punctuation works



\[TEST 5] Synthesize Text with Numbers

\[PiperTTS] Synthesizing: "the number 123"

\[PiperTTS] Converting text to tokens (text-mode): "the number 123"

\[PiperTTS] Normalized: "the number 123"

\[PiperTTS] Converting text to token IDs:

\[PiperTTS] Input: "the number 123"

\[PiperTTS]   't' ΓåÆ 32

\[PiperTTS]   'h' ΓåÆ 20

\[PiperTTS]   'e' ΓåÆ 18

\[PiperTTS]   ' ' ΓåÆ 3

\[PiperTTS]   'n' ΓåÆ 26

\[PiperTTS]   'u' ΓåÆ 33

\[PiperTTS]   'm' ΓåÆ 25

\[PiperTTS]   'b' ΓåÆ 15

\[PiperTTS]   'e' ΓåÆ 18

\[PiperTTS]   'r' ΓåÆ 30

\[PiperTTS]   ' ' ΓåÆ 3

\[PiperTTS]   '1' ΓåÆ 131

\[PiperTTS]   '2' ΓåÆ 132

\[PiperTTS]   '3' ΓåÆ 133

\[PiperTTS] Generated 16 token IDs

\[PiperTTS] Token IDs: 16 tokens

\[PiperTTS] Converting 16 phonemes to audio

\[PiperTTS] Phoneme IDs: 1 32 20 18 3 26 33 25 15 18 ...

\[PiperTTS] Model requires 3 input(s)

\[PiperTTS] Preparing input 0: input \[-1, -1]

\[PiperTTS] Preparing input 1: input\_lengths \[-1]

\[PiperTTS] Preparing input 2: scales \[3]

\[PiperTTS] Output 0: output

\[PiperTTS] Running ONNX inference with 3 inputs...

\[PiperTTS] Inference complete, extracting audio...

\[PiperTTS] Output shape: \[1, 1, 1, 6656]

\[PiperTTS] Total audio samples: 6656

\[PiperTTS] Audio range: \[-0.135365, 0.103448]

\[PiperTTS] Audio generation successful!

\[PiperTTS] Synthesis complete in 18ms

&nbsp; Audio samples: 6656

&nbsp; Γ£ô Numbers work



ΓòöΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòù

Γòæ     All Tests PASSED! Γ£ô                     Γòæ

ΓòÜΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓò¥

\[PiperTTS] Shutting down...

\[PiperTTS] Shutdown complete

PS C:\\Users\\conbe\\DevProjects\\repos\\JesterVoiceControlSystem\\out\\build\\x64-debug\\bin> ./simple\_tts\_audio\_test.exe

ΓòöΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòù

Γòæ     Simple TTS Audio Test                  Γòæ

ΓòÜΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓòÉΓò¥



\[1] Initializing Piper TTS...

\[PiperTTS] Constructor called

\[PiperTTS] Initializing with model directory: ../../../../data/voices/

\[PiperTTS] ONNX Runtime environment created

\[PiperTTS] Initialized successfully

\[2] Loading voice model...

\[PiperTTS] Loading voice: en\_US-joe-medium from ../../../../data/voices/en\_US-joe-medium.onnx

\[PiperTTS] Creating ONNX session...

\[PiperTTS] ONNX session created successfully

\[PiperTTS] Model has 3 input(s) and 1 output(s)

\[PiperTTS] Input names: input input\_lengths scales

\[PiperTTS] Output names: output

\[PiperTTS] Loading config from: ../../../../data/voices/en\_US-joe-medium.onnx.json

\[PiperTTS] Sample rate: 22050

\[PiperTTS] Inference params: noise\_scale=0.667, length\_scale=1, noise\_w=0.8

\[PiperTTS] Loaded 151 phoneme mappings

\[PiperTTS] Special IDs: pad=0, bos=1, eos=2, space=3

\[PiperTTS] Voice 'en\_US-joe-medium' loaded successfully

\[PiperTTS] Default voice set to: en\_US-joe-medium

\[3] Initializing Audio Manager...

\[AudioManager] Initializing audio subsystem (miniaudio)...

\[AudioManager] Configuration: 22050 Hz, 1 channel(s)

\[AudioDeviceManager] Initializing miniaudio...

&nbsp; \[IN]  0: Microphone (Realtek USB Audio) (2 channels) \[DEFAULT]

&nbsp; \[OUT] 0: 3 - G274QPF E2 (2- AMD High Definition Audio Device) (2 channels)

&nbsp; \[OUT] 1: SPDIF Interface (Realtek USB Audio) (2 channels)

&nbsp; \[OUT] 2: Speakers (Realtek USB Audio) (2 channels) \[DEFAULT]

\[AudioDeviceManager] Initialized (1 input, 3 output devices)

\[AudioManager] Using default input device: 0

\[AudioManager] Using default output device: 2

\[AudioOutput] Initialized (sample rate: 22050 Hz)

\[AudioManager] Output volume: 100%

\[AudioManager] Audio subsystem initialized successfully

\[4] Synthesizing speech...

\[PiperTTS] Synthesizing: "Hello! This is a test of the Piper text to speech system."

\[PiperTTS] Converting text to tokens (text-mode): "Hello! This is a test of the Piper text to speech system."

\[PiperTTS] Normalized: "hello! this is a test of the piper text to speech system."

\[PiperTTS] Converting text to token IDs:

\[PiperTTS] Input: "hello! this is a test of the piper text to speech system."

\[PiperTTS]   'h' ΓåÆ 20

\[PiperTTS]   'e' ΓåÆ 18

\[PiperTTS]   'l' ΓåÆ 24

\[PiperTTS]   'l' ΓåÆ 24

\[PiperTTS]   'o' ΓåÆ 27

\[PiperTTS]   '!' ΓåÆ 4

\[PiperTTS]   ' ' ΓåÆ 3

\[PiperTTS]   't' ΓåÆ 32

\[PiperTTS]   'h' ΓåÆ 20

\[PiperTTS]   'i' ΓåÆ 21

\[PiperTTS]   's' ΓåÆ 31

\[PiperTTS]   ' ' ΓåÆ 3

\[PiperTTS]   'i' ΓåÆ 21

\[PiperTTS]   's' ΓåÆ 31

\[PiperTTS]   ' ' ΓåÆ 3

\[PiperTTS]   'a' ΓåÆ 14

\[PiperTTS]   ' ' ΓåÆ 3

\[PiperTTS]   't' ΓåÆ 32

\[PiperTTS]   'e' ΓåÆ 18

\[PiperTTS]   's' ΓåÆ 31

\[PiperTTS] Generated 59 token IDs

\[PiperTTS] Token IDs: 59 tokens

\[PiperTTS] Converting 59 phonemes to audio

\[PiperTTS] Phoneme IDs: 1 20 18 24 24 27 4 3 32 20 ...

\[PiperTTS] Model requires 3 input(s)

\[PiperTTS] Preparing input 0: input \[-1, -1]

\[PiperTTS] Preparing input 1: input\_lengths \[-1]

\[PiperTTS] Preparing input 2: scales \[3]

\[PiperTTS] Output 0: output

\[PiperTTS] Running ONNX inference with 3 inputs...

\[PiperTTS] Inference complete, extracting audio...

\[PiperTTS] Output shape: \[1, 1, 1, 34048]

\[PiperTTS] Total audio samples: 34048

\[PiperTTS] Audio range: \[-0.401861, 0.28483]

\[PiperTTS] Audio generation successful!

\[PiperTTS] Synthesis complete in 64ms

\[5] Playing audio (34048 samples)...

&nbsp;   Duration: 1.54413 seconds

&nbsp;   Listen for sound from your speakers!



\[AudioOutput] Playback started

......................................................................................................................................................................

