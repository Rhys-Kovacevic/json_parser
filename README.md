# json-parser

A small C++14 command-line tool that extracts only the `name`, `description`, `hash`, and `index` fields from a variety of JSON layouts, built on top of the single-header [nlohmann/json](https://github.com/nlohmann/json) library.

It's aimed at trimming down large JSON dumps (e.g. game manifest/definition files with a `displayProperties.name` / `displayProperties.description` shape) into a minimal, uniform format.

## Supported input layouts

- A single top-level item object (e.g. `{ "displayProperties": {...}, "hash": ..., "index": ... }`)
- A top-level array of item objects
- A top-level object mapping keys (often hashes) to item objects
- Newline-delimited JSON (NDJSON), used as a fallback if the file doesn't parse as a single JSON document

## Field extraction rules

- `name` — taken from `displayProperties.name` if present, otherwise from a top-level `name` field
- `description` — taken from `displayProperties.description` if present, otherwise from a top-level `description` field
- `hash` — taken from a top-level `hash` field if present; otherwise, when parsing a key→item mapping, the object's key is used (converted to an integer if numeric)
- `index` — taken from a top-level `index` field if present

Items with a non-empty `name` are placed before items with an empty/missing `name` in the output, while preserving relative order within each group.

## Requirements

- A C++14 compiler (project ships as a Visual Studio solution/project)
- `json.hpp` (nlohmann::json single header, included in this repo)

## Building

Open `json parser.sln` in Visual Studio and build the `json parser` project. This produces a console executable.

Alternatively, compile directly:

```
cl /EHsc /std:c++14 "json parser\parser.cpp" /Fe:jsonparser.exe
```

## Usage

```
jsonparser <input.json> [output.json]
```

- If `output.json` is omitted, the filtered result is printed to stdout.
- If the parsed result contains a single item, the output is a JSON object; if it contains multiple items, the output is a JSON array.

### Example

```
jsonparser dump.json filtered.json
```

## Exit codes

| Code | Meaning |
| --- | --- |
| 0 | Success |
| 1 | Invalid arguments |
| 2 | Failed to open input file |
| 3 | Failed to parse JSON (including NDJSON fallback) |
| 4 | Parsed JSON is neither an object nor an array |
| 5 | Failed to open output file |
