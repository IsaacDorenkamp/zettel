v1.0.0
------
- Initial version.

v1.0.1
------
- Updated incorrect command descriptions, added description for "list"
- Added CHANGELOG.md

v1.1.0
------
- `zettel search` now outputs results in the same format as `zettel list`
- `zettel edit` no longer adds an excess newline when using `--details-only`
- `zettel view` no longer exits with a failure status code when exiting with Ctrl-C
- `zettel check` now also verifies Zettel titles.

v1.2.0
------
- `zettel search` now supports case-insensitive searches, still allowing for case-sensitive
  searches with the `--sensistive` or `-s` flag.
- `zettel search` now supports the use of regular expressions in full-text searches

v1.3.0
------
- Added `zettel meta` and `zettel read` to improve the ease of connecting `zettel` with other
  CLI tools.
- Added "Build and Install" section to README.md

v1.3.1
------
- Added `#include <mutex>` to logging.hpp as its absence caused a fresh build to fail

v1.3.2
------
- Fixed bug where `zettel edit` strips tags, leaving only those explicitly added by the command.
- Added "-d" as an alias for "--details-only" on `zettel edit`

v1.4.0
------
- Added support for Unicode characters in zettels
