# Instructions for coding agents

## Writing style

This applies to all text: comments, docs, dashboard text, error messages, commits and pull requests.

- Write like a normal person. Use short sentences and easy words.
- Avoid typical LLM phrasing.
- Start a function comment with one simple sentence that says what the function does.
- Use JSDoc, or the equivalent in other languages, to describe the return value.
- Leave the comment out if the name already says enough.
- NetStick is in prerelease. Until 1.0.0, docs only describe how it works now. Don't write things like "since version 0.9" or "an older server". Version numbers that the software needs, like in `firmware/CHANGELOG.md` and the release files, stay.

Good:

```ts
/**
 * Sync the stick with the server.
 * @returns Changes, or null if there are none
 */
```

Bad:

```ts
/** One round: returns what changed, or null when the server had nothing new. */
```

## No backwards compatibility

Until 1.0.0, don't write code for older servers, firmware or settings. The newest server only has to work with the newest firmware. Still never erase files of the user.

The database is the exception. A new server has to keep the data of the old one, so add an upgrade to `server/src/db.ts` if you change the tables.

## Checks

Run `npm run typecheck` and `npm test` in `server/` before you commit.

For changes in `firmware/`, follow `firmware/CODE-STYLE.md`, run `firmware/tools/format.sh` and build all boards. See `firmware/README.md`.

## Version

The dashboard shows the version from `server/package.json`, so people can see if an update worked. Raise it in every pull request that changes the server: `npm version minor --no-git-tag-version` for something new, `patch` for a fix. Say what is new in `server/CHANGELOG.md`. The dashboard shows those lines after an update.

For changes in `firmware/`, raise `PROJECT_VER` in `firmware/CMakeLists.txt` and say what is new in `firmware/CHANGELOG.md`. The dashboard shows those lines before an update.

Start the description of every firmware pull request with the flash and RAM usage from `idf.py size`. `firmware/tools/build.sh` shows it at the end of the build, also in the checks on GitHub.
