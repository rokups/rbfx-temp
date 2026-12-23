Basis Universal: https://github.com/BinomialLLC/basis_universal

Version: tag `v2_50`, commit `9bebe16726b3a61c8c213eeee3b7cffb462ef34e`.

This directory is a filtered `git subtree`. The upstream repository is larger than 300 MB, so the subtree has only the
files that the build needs. The upstream files have no changes. These files are local: `CMakeLists.txt`, `README.md` and
`zstd/zstd.h`. The last file points to `Source/ThirdParty/zstd`, which replaces the upstream copy of zstd.

To update to a newer tag, first make the filtered commits. The commits are reproducible. `git subtree` needs the commit of
the current version too.

```sh
git clone https://github.com/BinomialLLC/basis_universal.git /tmp/basis_universal
cd /tmp/basis_universal
filter() {
    date=$(git log -1 --format=%cI "$1")
    tree=$(git ls-tree "$1" -- transcoder encoder basisu_tool.cpp basisu_tool_help.h basisu_tool_test_codecs.inl \
        basisu_text_image.cpp basisu_text_image.h LICENSE LICENSES NOTICE | git mktree)
    commit=$(GIT_AUTHOR_NAME=rbfx GIT_AUTHOR_EMAIL=rbfx@localhost GIT_AUTHOR_DATE=$date \
        GIT_COMMITTER_NAME=rbfx GIT_COMMITTER_EMAIL=rbfx@localhost GIT_COMMITTER_DATE=$date \
        git commit-tree -m "basis_universal $1, filtered for rbfx" "$tree")
    git branch "filtered-$1" "$commit"
}
filter v2_50
filter <new tag>
```

Then merge the new version in the root directory of rbfx:

```sh
git fetch /tmp/basis_universal filtered-v2_50
git fetch /tmp/basis_universal filtered-<new tag>
git subtree merge --prefix=Source/ThirdParty/basis_universal --squash FETCH_HEAD
```

After the update, change the version in this file. Compare the source lists in `CMakeLists.txt` with the upstream file.
