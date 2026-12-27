# Firebase Realtime Database rules

`firebase.rules.json` is the deployable Realtime Database policy. Publish the
whole file from Firebase **Rules**; parent rules affect every descendant.

## Access model

There is one database administrator: `dimasi4ek229@cb4.game`.
`Sanch` and `qwertyuiopaj1234` are ordinary Firebase accounts. Their only
special access is the cheat-only CCP interface implemented locally in the game;
they cannot obtain event, moderation, profile, flag, room, report, root-read or
root-write rights with a direct RTDB request.

| Path | Read | Write |
| --- | --- | --- |
| `/AzumBuff`, `/FlashSale`, `/Christmas` | Anyone | Owner only; values `0` or `1` |
| `/Tier` | Anyone | Owner only; Battle Pass chapter values `1`, `2`, or `3` |
| `/event` | Signed-in `@cb4.game` password accounts | Owner only; values `0..7` |
| `/banner`, `/bans` | Signed-in `@cb4.game` password accounts | Owner only |
| `/reports` | Owner only | A player may create a report; owner may maintain all reports |
| `/users/<nick>` | Signed-in `@cb4.game` password accounts | Matching account with the game's `w` secret, or owner |
| `/rooms/<room>` | Signed-in `@cb4.game` password accounts | Specific owner/slot rules, with owner maintenance access |
| Root and unknown root paths | Owner only | Root `.write` is `false` |

The owner remains protected from a self-ban. Other accounts, including qwerty,
are not protected as administrators.

## Room modes

Legacy room metadata has only `owner`, `ph`, and `w`, and remains a normal
four-player room. A Versus room adds the immutable shared record
`mode: "versus"`, `cap: 2`, and `killer: 0`. The player-slot rule reads that
record and accepts only slots `0` and `1` for a Versus room, so a direct RTDB
write cannot create a third or fourth human participant. Slot `0` is Killer;
slot `1` is Survivor.

## Profile and gift validation

Profiles require a valid nickname, the required progress fields and the write
secret `w`. Cups and candies are capped at ten million; an ordinary save cannot
raise a balance by more than `1000` at once. The owner is exempt from the
maintenance cap.

Gift counters `poop`, `cake`, `bear`, `rocket` and `emerald` are capped at
`0..999`. A player can update their own counter; another authenticated player
can only add one through the guarded gift path. Unknown gift keys are rejected.
`rose` and `emerald_hue` are retired fields: the cleanup page can remove old
stored values, but the rules do not accept new unknown keys.

## Checking and publishing

```sh
python3 -m json.tool firebase.rules.json
python3 tools/test_db_rules.py
python3 tools/test_admin_panel.py
```

The tests verify value bounds, owner-only database powers, normal own-profile
access for Sanch and qwerty, and the cleanup page's fake Firebase flow.
