#!/usr/bin/env python3
"""
Build script for Jester Voice Control System
Simplifies CMake configuration and build process
"""

import argparse
import os
import platform
import subprocess
import sys
from pathlib import Path

def run_command(cmd, cwd=None):
    """Run a command and print output"""
    print(f"Running: {' '.join(cmd)}")
    try:
        result = subprocess.run(cmd, cwd=cwd, check=True, capture_output=False)
        return result.returncode == 0
    except subprocess.CalledProcessError as e:
        print(f"Error: Command failed with exit code {e.returncode}")
        return False

def main():
    parser = argparse.ArgumentParser(description="Build Jester Voice Control System")
    parser.add_argument('--clean', action='store_true', help='Clean build directory before building')
    parser.add_argument('--config', choices=['Debug', 'Release'], default='Release', help='Build configuration')
    parser.add_argument('--generator', default='Ninja', help='CMake generator to use')
    parser.add_argument('--run', action='store_true', help='Run the application after building')
    
    args = parser.parse_args()
    
    # Get project root
    project_root = Path(__file__).parent
    build_dir = project_root / 'build'
    
    # Clean if requested
    if args.clean and build_dir.exists():
        print("Cleaning build directory...")
        import shutil
        shutil.rmtree(build_dir)
    
    # Create build directory
    build_dir.mkdir(exist_ok=True)
    
    # Configure
    print(f"\nConfiguring project with {args.generator}...")
    cmake_args = [
        'cmake',
        '-B', str(build_dir),
        '-G', args.generator,
        f'-DCMAKE_BUILD_TYPE={args.config}',
        str(project_root)
    ]
    
    if not run_command(cmake_args):
        print("Configuration failed!")
        return 1
    
    # Build
    print(f"\nBuilding project ({args.config})...")
    build_args = [
        'cmake',
        '--build', str(build_dir),
        '--config', args.config
    ]
    
    if not run_command(build_args):
        print("Build failed!")
        return 1
    
    print("\n✅ Build successful!")
    
    # Run if requested
    if args.run:
        print("\nRunning application...")
        exe_name = 'JesterVoiceControlSystem'
        if platform.system() == 'Windows':
            exe_name += '.exe'
        
        exe_path = build_dir / 'bin' / args.config / exe_name
        if not exe_path.exists():
            exe_path = build_dir / 'bin' / exe_name
        
        if exe_path.exists():
            os.chdir(project_root)  # Run from project root so config paths work
            subprocess.run([str(exe_path)])
        else:
            print(f"Error: Executable not found at {exe_path}")
            return 1
    
    return 0

if __name__ == '__main__':
    sys.exit(main())
