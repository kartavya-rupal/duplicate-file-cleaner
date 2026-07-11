# DupCleaner

A C++17 command-line utility that recursively scans folders, detects duplicate files using hashing, generates timestamped reports, and optionally deletes duplicates safely.

## Features
- Recursive folder scan
- Duplicate detection using file size + hashing
- Progress indicator
- Timestamped report export
- Safe delete mode with confirmation

## Build
```bash
g++ -std=c++17 -Iinclude src/*.cpp -o dupcleaner.exe
```

## Run
```
./dupcleaner.exe test
```

