# The guides of every oat release

One folder per release, as published at library.oat.im: `v0.2.4/` is
the site as it was at that tag. The `docs` workflow on `main` adds a
folder when a release is tagged and never changes it afterwards. The
published site is these folders plus `latest/`, which is built from
`main` each time and is not kept here.

Nothing is edited here by hand. To build a release's folder again, run
the `docs` workflow from the Actions tab and name the release.
