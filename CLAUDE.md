# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working in this repository.

## Project Overview

This is a **multi-protocol media server** written in C++11, supporting the ingestion and distribution of live streams. It runs as a single process (`app`).

## Build and Run

All build and run operations require entering the `bin` directory and using the `run.sh` script.
```bash
cd bin
# Clean build
./run.sh -b clean
# Build all
./run.sh -b all
# Run the media server with the configuration
./run.sh r
# Equivalent to: cd bin && ./app -c ./data/conf/full.json
# Run unit tests
./run.sh -r unit_tests
```

## Architecture

### Entry Point
- [src/apps/main.cpp](src/apps/main.cpp) - Creates `nsMedia::MediaSrv::Run(cfgfile)`

## Test Structure

Unit tests use Google Test and are located in [src/tests/](src/tests/). Build and run them as follows:
```bash
cd bin
./run.sh -b all
./run.sh -r unit_tests
```
