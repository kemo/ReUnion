# [ReUnion](https://github.com/rehlds/reUnion) Changelog

---

## `0.2.0.34-gamerz.2` - 2026-12-04 (fork kemo/ReUnion)

Audit of the fork: [docs/audit-2026-12.md](docs/audit-2026-12.md). The ids do not change.

### Security
- The log line went to the engine as a printf format: with `LoggingMode` 2 or 3 a player name with `%n` wrote server memory.
- A query flood with the forged address of a player banned the player for `QueryFloodBanTime`. The limiter no longer bans loopback or the address of a connected player.
- The ban list was scanned for every packet; a flood with forged sources could make each game packet about 190 times slower (5 000 bans). The list is now a map.
- Flood bans write at most 8 log lines per 3 seconds, then a count.
- The RevEmu, Old RevEmu and SteamEmu log lines mask the auth key (it is the login of the player).
- Bounds: the Old RevEmu ticket (2 bytes past the end), short query commands, the Steam ticket offset (wrap), API indexes and sizes.
- Config: no crash with another section before `[QueryLimiterExceptIP]`, no endless loop on a long line of zeros, no crash on a NULL plugin path; an empty IP option means no address.

### Changed
- `reu_bans` lists the bans sorted by address; one `reu_unban` lifts a ban set twice.
- `GetAuthKeyKind` of the API gives the real key kind (it always gave `REU_AK_UNKNOWN`).
- A malformed command such as `conXYZ` now goes to the engine.

### Added
- Unit tests with golden id and query tables (`./test-linux.sh`), fuzz targets (`./fuzz-linux.sh`), a packet benchmark (`./bench-linux.sh`) and a CI workflow without secrets.

### Removed
- Code that nothing called (a second Rijndael, MurmurHash3 128, the bit stream code of CSizeBuf). The build is clean with `-Wall -Wextra`.

## `0.2.0.34-gamerz.1` - 2026-12-03 (fork kemo/ReUnion)

### Added
- `GamerzKeyPrefix`, `GamerzIdPrefix`, `GamerzTrusted_IP`: the players of the GAMERZ.ba browser door get their own id prefix (`STEAM_9:Y:Z`). The rule needs a RevEmu2013 HDD serial key with the prefix and a connection from loopback or the trusted address.

## [`0.2.0.13`](https://github.com/rehlds/ReUnion/releases/tag/0.2.0.13) - 2024-06-30

### Added
- Added `reunion2018` prefixes for SteamID as an authkey type for compatibility with dev version of Reunion `AuthVersion >= 3`

### Fixed
* Fixed collisions of `SteamIDs` with `AuthVersion >= 3`, due to truncation of authkey to 31 chars (Thanks for report, Alexs)
* Fixed collisions of `SteamIDs` issued to non-unique serial numbers `0000_0000_0000_0000_0000_0100_0000_0000`
  (for clients with bad `HDDsn`, SteamID will be based on VALVE_ by IP)

> [!WARNING]
> CONFIG UPDATED

**Full Changelog**: [0.2.0.6...0.2.0.13](https://github.com/rehlds/ReUnion/compare/0.2.0.6...0.2.0.13)

## [`0.2.0.6`](https://github.com/rehlds/ReUnion/releases/tag/0.2.0.6) - 2014-06-21

### Added
- Added game tags using CVar `sv_tags`.
- Added new option `IDClientsLimit` for sets max number of clients from single steamid (Useful for debugging with multiple instances clients).

### Fixed
- Fixed `*sid` from userinfo.
- Fixed can't connect to game server when server is paused.

> [!WARNING]
> CONFIG UPDATED
> DO NOT UPDATE `.SO` WITHOUT CONFIG UPDATE

> [!CAUTION]
> IN THIS VERSION THE LENGTH OF `SteamIdHashSalt` MUST EXCEED `31` CHARACTERS

**Full Changelog**: [0.2.0.6](https://github.com/rehlds/ReUnion/compare/legacy-archive...0.2.0.6)

---

# Legacy Beta-releases

## [`0.1.0.137`](https://github.com/rehlds/ReUnion/releases/tag/legacy-archive) - 2023-01-20

### Changed
- Major refactoring of `QueryLimiter`

## [`0.1.0.135`](https://github.com/rehlds/ReUnion/releases/tag/legacy-archive) - 2019-10-26

### Changed
- `API` expanded.

### Added
- Added IP Whitelist for `QueryLimiterExceptIP` setting.

## [`0.1.0.133`](https://github.com/rehlds/ReUnion/releases/tag/legacy-archive) - 2018-11-05

### Changed
- Improved protection against attacks. Requires latest `ReHlds`.

### Fixed
- Fixed buggy client freeze fix not working.

## [`0.1.0.130`](https://github.com/rehlds/ReUnion/releases/tag/legacy-archive) - 2018-11-05

### Fixed
- Fixed display of avatars

## [`0.1.0.129`](https://github.com/rehlds/ReUnion/releases/tag/legacy-archive) - 2018-11-05

### Fixed
- Fixed a bug in processing `query requests` (thx `BombermaG`). Most likely it has nothing to do with the `TAB problem`, but just in case.

## [`0.1.0.127`](https://github.com/rehlds/ReUnion/releases/tag/legacy-archive) - 2018-11-05

### Fixed
- Fixed beta errors.

### Added
- Now it runs HLTV and can separately filter requests from several ports of one IP (the number is specified in the config).

> [!WARNING]
> Don't forget to install hash salt.

## [`0.1.0.125`](https://github.com/rehlds/ReUnion/releases/tag/legacy-archive) - 2018-11-05

### Added
- Backported old `API` support.

## [`0.1.0.123`](https://github.com/rehlds/ReUnion/releases/tag/legacy-archive) - 2018-11-05

### Added
- New auth

## [`0.1.0.113`](https://github.com/rehlds/ReUnion/releases/tag/legacy-archive) - 2018-11-04

### Fixed
- Fixed bug with sending empty list of players when `QueryFloodBanTime` = `0` (thanks to `HUNTERsp4x`). Those who don't have `0` can stay on `112`.

## [`0.1.0.112`](https://github.com/rehlds/ReUnion/releases/tag/legacy-archive) - 2018-11-04

### Changed
- Some code refactoring

## [`0.1.0.92d`](https://github.com/rehlds/ReUnion/releases/tag/legacy-archive) - 2021-01-04

### Added
- Added config option QueryFloodBanLevel

### Fixed
- Fixed SmartSteamEmu authorization on linux servers

## [`0.1.0.92c`](https://github.com/rehlds/ReUnion/releases/tag/legacy-archive) - 2019-10-26

### Added
- Added some security checks.

### Changed
- Extended `API`.

## [`0.1.0.92`](https://github.com/rehlds/ReUnion/releases/tag/legacy-archive) - 2018-02-11

### Added
- Added `EnableQueryLimiter` option

### Changed
- `QueryFloodBanTime` can be set to 0 to block flood without ban

## [`0.1.0.89`](https://github.com/rehlds/ReUnion/releases/tag/legacy-archive) - 2018-01-07

### Fixed
- `Hotfix`: Requires `ReHLDS API` not lower than `3.4.X.X`.
