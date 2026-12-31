# Working on INTMON

## Publishing a release

Cloud sessions can't create GitHub releases. When a release (or anything else) has to be
published from a personal computer, give the maintainer one block to paste into Terminal
that does the whole job, with each step chained by `&&`, and say in a line what it will do.
For a release it should download the ZIPs built by CI for the merged commit, take the notes
from `macos/RELEASE-NOTES.md`, and attach both the Windows and the Mac ZIP. Afterwards,
check that the release and the README download links work.
