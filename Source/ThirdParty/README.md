# Third-party libraries

## highway

`highway` is a `git subtree` of <https://github.com/google/highway>. The current version is 1.4.0.

To update it, start with a clean working tree. Run this command from the repository root, with the tag of the new version:

```sh
git subtree pull --squash --prefix=Source/ThirdParty/highway https://github.com/google/highway <tag> -m "Update highway to <version>"
```

Then do these steps:

1. Change the version in this file.
2. Check that the `HWY_*` definitions in `Source/ThirdParty/CMakeLists.txt` are still necessary and still have an effect.
3. Build the engine and run the tests with `URHO3D_SSE` set to `OFF`, `auto` and `AVX2`.

The command makes a merge commit. A plain `git rebase` drops this commit and puts the files in the wrong folder.
Merge `master` into your branch instead.
