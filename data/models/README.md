# AI Models Directory

This directory contains AI models that are automatically downloaded by CMake.

## Contents

- `whisper-base.bin` - Whisper ASR model (74 MB) [Future]
- `whisper-*.bin` - Other Whisper model sizes [Future]

## Notes

- Models are **not** committed to Git (they're large files)
- They are automatically downloaded during CMake configure
- Download can be disabled with `-DJESTER_DOWNLOAD_MODELS=OFF`

## Manual Download

If automatic download fails, you can manually download models from:
- Whisper: https://huggingface.co/ggerganov/whisper.cpp

Place them in this directory.
