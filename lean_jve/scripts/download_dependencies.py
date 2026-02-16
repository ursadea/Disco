import os
import urllib.request
import zipfile
import sys


def download(url, out_path, desc):
    print(f"Downloading {desc}...")
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    try:
        urllib.request.urlretrieve(url, out_path)
        print(f"  ✓ Downloaded {desc}")
        return True
    except Exception as e:
        print(f"  ✗ Failed to download {desc}: {e}")
        return False


def main():
    root = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))

    # 1. ONNX Runtime
    print('[1/3] ONNX Runtime')
    ort_version = '1.17.0'
    ort_url = f'https://github.com/microsoft/onnxruntime/releases/download/v{ort_version}/onnxruntime-win-x64-{ort_version}.zip'
    ort_zip = os.path.join(root, 'external', 'onnxruntime', 'ort.zip')
    ort_dir = os.path.join(root, 'external', 'onnxruntime', f'onnxruntime-win-x64-{ort_version}')
    if os.path.exists(ort_dir):
        print('  Already exists, skipping')
    else:
        if download(ort_url, ort_zip, 'ONNX Runtime (~100MB)'):
            print('  Extracting...')
            with zipfile.ZipFile(ort_zip, 'r') as z:
                z.extractall(os.path.join(root, 'external', 'onnxruntime'))
            os.remove(ort_zip)
            print('  ✓ Extracted')

    # 2. miniaudio
    print('[2/3] miniaudio')
    miniaudio_url = 'https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h'
    miniaudio_path = os.path.join(root, 'external', 'miniaudio', 'miniaudio.h')
    if os.path.exists(miniaudio_path):
        print('  Already exists, skipping')
    else:
        download(miniaudio_url, miniaudio_path, 'miniaudio header')

    # 3. TTS model (en_US-joe-medium)
    print('[3/3] TTS Model (Piper VITS - en_US-joe-medium)')
    tts_base = 'https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/joe/medium'
    tts_model = os.path.join(root, 'models', 'tts', 'en_US-joe-medium.onnx')
    tts_config = os.path.join(root, 'models', 'tts', 'en_US-joe-medium.onnx.json')
    if os.path.exists(tts_model):
        print('  Model exists, skipping')
    else:
        download(f'{tts_base}/en_US-joe-medium.onnx', tts_model, 'TTS model (~60MB)')
    if os.path.exists(tts_config):
        print('  Config exists, skipping')
    else:
        download(f'{tts_base}/en_US-joe-medium.onnx.json', tts_config, 'TTS config')

    print('\nAll dependencies downloaded!')


if __name__ == '__main__':
    main()
