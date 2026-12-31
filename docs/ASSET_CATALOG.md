# RigX asset catalog

The Library and rig browser share the catalog in source/core/AssetCatalog. Opening the Library enumerates files and reads the small factory manifest. A full integrity audit is explicit. No hashing or directory scan is added to processBlock.

## Factory inventory

Each installed assets/starter_pack/Factory directory should contain Factory.rigassets and the included rig files. The manifest records a stable ID, kind, relative path, creator, origin, distribution status and SHA-256 fingerprint. An entry documents a dependency even if its file is absent. Older installations without a manifest retain loose factory preset discovery. A malformed manifest reports an error while leaving the personal collection accessible.

The five selected Amalgam Audio amp-and-cab captures are local-only. Their metadata can ship. Their model files must stay out of distribution archives pending written clearance. Extra files under Factory/NAM do not become factory content automatically. Unknown personal assets carry no redistribution grant.

## Resolution and compatibility

- Existing schema 2 and 3 rigs and absolute paths remain supported.
- A factory NAM stored in the designated NAM directory uses factory:// followed by its filename when saved in an amp slot.
- When saving a personal rig, the existing a and b fields remain available to older builds. Optional relativeA and relativeB hints use rig:// for descendants of the rig folder or library:// for descendants of the chosen Library folder.
- An existing absolute path wins. When it is missing, the loader can use a matching filename under the new root. Relative references exclude parent traversal, absolute path segments and symbolic links. The loader does not search the entire disk or pick arbitrary matches.
- A matching relative filename alone does not verify content. Use the integrity audit to check known fingerprints. User files have no baseline unless one is supplied.
- The dependency inventory includes NAM amps and pedals, AIDA-X, both cabinet IR positions, convolution reverb and hosted plugin identifiers. The browser counts missing references before loading. An inventory check cannot establish that a plugin will instantiate or that a file decodes.
- Host snapshots, MIDI mappings, parameter IDs, automation and audio processing keep their existing formats. Moving a standalone preset does not rewrite DAW sessions.

## Validation

Run these from the repository root in PowerShell.

```powershell
./build-release/Release/RigXTests.exe --asset-catalog
./build-release/Release/RigXTests.exe --factory
python tests/check_factory.py
python tests/check_factory.py path/to/new-release.zip
```

The catalog test checks factory integrity and exercises missing, changed, duplicate, relocated, legacy and invalid references with isolated fixtures. AssetCatalog::verify compares content fingerprints and records duplicate IDs without deleting or merging files. Rigs use LF-normalized text for hashes. Capture and impulse files use exact bytes. The factory rendering test requires locally installed captures to exercise all tones.

The ZIP checker expects both the standalone and VST3 factory trees, rejects restricted capture files and requires current copies of the manifest and presets. Use --legacy only for historical pre-catalog ZIPs. These checks do not replace clean-machine installation tests.
