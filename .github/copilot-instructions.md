# Project Guidelines

## Release Process

- Before a release, check `npm view node-sword-interface version`, Git status, local and remote tags, the remote branch, npm authentication (`npm whoami`), and existing stages (`npm stage list node-sword-interface`). Stop on conflicting versions, tags, stages, or unrelated worktree changes.
- Do not run `npm run release` or `npm run pub` in the working tree: `scripts/release.sh` bumps and pushes a patch commit/tag before `npm run pub` destructively removes `build`, `node_modules`, `sword`, `sword_build`, and the tracked `test` directory.
- Confirm `npm stage` is available. If the installed npm lacks it, use a compatible newer npm through `npx --yes --package npm@12.2.3 npm`, after checking its Node engine requirements. Verify staging support and authentication before creating the release.
- To stage a patch release safely, bump `package.json` without updating the ignored lockfile or automatically creating a commit/tag (`npm --no-package-lock --ignore-scripts version patch --no-git-tag-version`). Commit the version change with the required commit trailers, create an annotated tag without a `v` prefix, and push the release commit and tag.
- Export the exact tag with `git archive` into a fresh temporary directory outside the working tree, excluding `test/` to match the normal publish cleanup. Stage that clean copy with `npm stage publish <directory>`; a `--dry-run` first can verify its contents. Do not copy ignored build artifacts into the package. Remove only the temporary directory created for the release afterward.
- If staging fails after pushing, do not create another patch release or rerun `npm run release`. Check for an existing stage and retry staging the same tag if needed.
- Verify the stage with `npm stage list node-sword-interface` and report its ID and status. A validating or staged package is not yet published: do not approve it unless requested. Check `npm view node-sword-interface version` separately and report the published version.
