# Project Guidelines

## Release Process

- Check `npm view node-sword-interface version`, local Git status, and existing tags before starting a release.
- `npm run release` runs `scripts/release.sh`: it increments the patch version and creates a version commit/tag, pushes the commit and tag, then runs `npm run pub`.
- Confirm the npm staging command is available before running the release script. Its publish step runs `rm -rf build node_modules sword sword_build test` before `npm stage publish ./`; that cleanup is destructive, and `npm stage` is not a standard npm command.
- If staging fails after the release commit and tag have been pushed, do not rerun `npm run release` because it will create another patch release. Resolve staging for the already-tagged version, then verify the published version with `npm view node-sword-interface version`.
