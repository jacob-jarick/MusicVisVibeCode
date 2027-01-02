# About

I do actual development but I wanted to have some purely vibe coded projects for both recreation and for testing agentic coding.

Please see folder Manifest for actual markdown files used to guide agents.

**Readme.md** will always be human facing docs, notes, overviews. readme should be simple plain english always.

**Manifest.md** are plain english specs and tech details.

agents should never update anything under `./Manifest` directory without explicit permission from the human user.

that folder is entirely human controlled to prevent agent drift like a backrooms nightmare (replica fading / copy of a copy degredation).

Agents should ignore `ProjectSummary.md` this is a flattened generated file used share with web chat LLMs etc - its not for the project its for discussing the project outside of agents.

Agents should start by reading  `./Manifest/Readme.md` and `./Manifest/Manifest.md`

If a `Manifest.md` is not synced from its `Readme.md` in the same directory OR a `Manifest.md`  needs correction, this should be confirmed with the user first and updated BEFORE any coding takes place.

# Goal

The files:

- `./Readme.md` and contents of `./Manifest` should allow for full recreation of the project as a subjective benchmark test for models.
