# TTS Voices Directory

This directory contains TTS voice models that are automatically downloaded by CMake.

## Contents

- `en_US-lessac-medium.onnx` - Piper TTS voice (18 MB) [Future]
- `en_US-lessac-medium.onnx.json` - Voice configuration [Future]

## Notes

- Voices are **not** committed to Git (they're large files)
- They are automatically downloaded during CMake configure
- Download can be disabled with `-DJESTER_DOWNLOAD_MODELS=OFF`

## Manual Download

If automatic download fails, you can manually download voices from:
- Piper Voices: https://huggingface.co/rhasspy/piper-voices

Place them in this directory.
