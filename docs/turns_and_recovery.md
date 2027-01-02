# Turns and recovery

What can the party do while everyone is recovering, on the monsters' turn, or while it's walking in turn-based mode?
In vanilla MM7 that depends on the key, the item and the screen, and most of what doesn't work just does nothing.
OpenEnroth follows a few rules instead. This page compares the two and explains each difference. Spells that wait for a
target, like Telekinesis, and the spells of hirelings aren't covered yet.

## The rules

1. What costs nothing works at any time while the party is awake, like the pack, books and letters. Some things cost
   nothing but still need somebody who can act: doors, switches, chests, conversations, yelling and opening the spell
   book. Resting, leaving turn-based mode and picking a character have limits of their own, see the tables.
2. What costs a turn or recovery needs a character who can act right now, and that character pays for it. In turn-based
   mode it's the one whose turn it is. In real time it's one who has recovered.
3. What is refused says why in the status bar, with the error sound. Space makes no sound, because it repeats while
   held. The keys for attacking, quick casting and passing, a plain click on a monster and picking a character say
   nothing at all. Players use them all the time while they wait for someone to recover.
4. A reason that waiting doesn't change comes first. A sword used on a portrait "can not be used that way", no matter
   whose turn it is.
5. The movement stage is for moving. Doors still work, because one can be in the party's way. Chests and conversations
   do too, refusing them isn't worth it.

## When nobody can act

Attacks, spells and potions cost recovery, the time until a character can act again. In turn-based mode it decides when
their next turn comes. Every round of that mode has three stages. First the monsters walk, then characters and monsters
take turns, and then the party can move a short way. The last one is the movement stage.

A conscious character is one who isn't asleep, paralyzed, unconscious, dead, petrified or eradicated.

The active character is the one with the frame around the portrait. At times nobody is active, and most of the
differences below are about these times.

| State | Active character | What a refusal says |
| --- | --- | --- |
| Real time | One who has recovered. Nobody while everyone is recovering or not conscious. | "Nobody is in a condition to do anything!" |
| Turn-based mode, a character's turn | The one whose turn it is. | "It's not X's turn", when another one tries to act |
| Turn-based mode, the monsters' turn | Nobody. The monsters walk at the start of a round, and later each one attacks when its turn comes. | "It's not your turn" |
| Turn-based mode, the movement stage | The one who's up next. Nobody if a monster or a peasant is. | "You can only move now" |

If the problem is the character, the game says that instead, for example "That player is Dead".

## What changes

The OpenEnroth column says how the game is meant to work. While the linked issue is open, some of it is still missing.

### Items used on a portrait

In vanilla no item works while the monsters walk or in the movement stage, and nothing says why. The rows below are
about the rest of the time.

| Action | Vanilla MM7 | OpenEnroth | Why |
| --- | --- | --- | --- |
| Potion | The active character hands it over and recovers for it, even if they are still recovering. Then only the longer recovery counts. With nobody active the first character recovers for it in real time, and a monster that is attacking loses its turn. | Needs a character who can act. In real time that's the active one, or the first one who has recovered. | A recovering character picked on the character screen could hand over potion after potion. [#3100], [#3111] |
| Potion for somebody else in turn-based mode | The one who hands it over pays for an attack. The potion's recovery is booked under the drinker, whose next attack then costs that much. | The one who hands it over pays for the potion, and the drinker's next attack costs what it always does. | The wrong character paid. [#3111] |
| Spell scroll | The character it's used on reads it, even while recovering or on someone else's turn. In turn-based mode whoever's turn it is loses it, a monster too. | Only the character whose turn it is can read one. In real time the reader has to have recovered. | Handing over a potion is up to the one who has it, but a scroll is cast by its reader. [#3111] |
| Book, letter, instrument, Genie Lamp, Red Apple, Horseshoe, Temple in a Bottle | Costs nothing. | Costs nothing, and works at any time. | Rule 1. [#3100] |
| Item that can't be used, like a sword | Says that it "can not be used that way". | Says so at any time. | Rule 4. [#3100] |
| Temple in a Bottle inside the temple | Nothing happens. | "You are already inside the bottle!" | Rule 3. [#3212] |
| Any item that can be used, while the party sleeps | A potion is drunk. A scroll isn't read, because its reader is asleep. | "You can't do that while sleeping!" | Sleeping characters don't do anything. [#3111] |
| Potion while the party waits | The rest of the wait passes at once, and the potion's recovery with it. | The wait stops where it is, and the recovery stays. | The potion was free. [#3111] |
| The screen a potion or a scroll is used on | The character screen, the map and the menus close. A chest closes too, but a pack opened in a chest or a shop goes back there. Houses and conversations usually stay open. A scroll for a spell on an item always goes to the game. | It always goes back to the game, from a chest, a shop or a conversation too. Items that cost nothing leave the screen open. | Time stands still on these screens. If the last character who can act drinks a potion there, nobody can go on. [#3088], [#3111], [#3381] |

### Pack and keys

| Action | Vanilla MM7 | OpenEnroth | Why |
| --- | --- | --- | --- |
| Open the pack | A click on the active character's portrait or their number key opens it, so on the game screen it stays closed while nobody is active. | I opens it at any time. With nobody active it's the first character's pack, even if they are dead. Items in it can be moved and equipped. | Rule 1. [#3354] |
| Mix potions | Works whenever the pack of a conscious character is open. An explosion hurts and closes the pack the way a potion does, but costs no recovery. | Works the same. An explosion also goes back to the game from a chest or a shop, and costs the mixer as much recovery as a potion, on top of what they have left. Out of turn it moves their next turn back. | Mixing costs nothing, so rule 1 applies. An explosion does, so rule 2 applies, but nobody plans one, so it isn't refused. [#3444] |
| Use a potion on an item, to harden it, recharge a wand or enchant a weapon for a while | Costs nothing, and works whenever the pack of a conscious character is open. | Works the same. | Rule 1. |
| Spell book (C) | Opens for the active character if they have recovered. Otherwise nothing happens, and in the movement stage neither. Underwater it shows a message. | Opens only for a character who can act now, and says why it doesn't. In a shop or a conversation nothing happens. | Rule 3. In OpenEnroth a character picked on the map could also cast on someone else's turn. [#3391], [#3429] |
| Yell (Y) | Works while somebody is active, in the movement stage too. Otherwise nothing happens. | Says why it doesn't work, also in the movement stage. Works once per press. | Rules 3 and 5. The error sound would repeat while the key is held. [#3391] |
| Rest (R) in turn-based mode | "You can't rest in turn-based mode!", without a sound. | The same text, with the error sound. | Rule 3. [#3391] |
| Leave turn-based mode (Enter) | Works in the movement stage or if a character is up next. If a monster is, nothing happens. | Always works while the monsters walk, too. While a monster attacks it says "It's not your turn". | Pressing Enter twice in a row should always leave the mode again. [#3391] |
| Attack (A), quick cast (S), pass (B) | End the movement stage, whoever is up next. In the other stages and in real time nothing happens while nobody is active. | The same. | These keys are held down in a fight, and the message would come up all the time. |

### Clicks and Space

Space does the same as a click on a door, a person or something on the ground. It doesn't attack.

| Action | Vanilla MM7 | OpenEnroth | Why |
| --- | --- | --- | --- |
| Door, switch | Always works. With nobody active a random character stands in for the active one. | Always works in the movement stage. If nobody is active then, the first conscious character opens it. At other times it needs somebody active, and says why it doesn't work. | Rules 1 and 5. Opening a door costs nothing, but somebody has to do it, and set off its trap. [#3391], [#3443] |
| Chest | Works while somebody is active, in the movement stage too. Otherwise nothing happens. | The same as a door. | The same as for a door. [#3391], [#3443] |
| Talk to someone | A conversation works while somebody is active, in the movement stage too. Otherwise nothing happens. People who only say one line always say it. | The same as a door. | The same as for a door. [#3391], [#3443] |
| Click on a hostile monster | Attacks, or ends the movement stage. In the other stages and in real time nothing happens while nobody is active. | The same. | Players click all the time in a fight, like holding A. |
| Shift+click on a monster | Casts the quick spell, or does nothing without a fitting one. Nothing happens in the movement stage or while nobody is active. | Attacks if there's no quick spell to cast. Ends the movement stage. Says why it doesn't work while nobody is active. | Every click on a monster ends the stage. Vanilla tries to do that here too, but sets the flag in the wrong place. [#1492], [#3389], [#3391] |
| Steal (Ctrl+click) | Ends the movement stage only if the active character can steal and stands close enough. Nothing happens while nobody is active. | Always ends the movement stage. Says why it doesn't work while nobody is active. | The same as for Shift+click. [#3389], [#3391] |
| Pick up an item, search a body | Always works. | The same. | Rule 1. |

### Who is active

| Action | Vanilla MM7 | OpenEnroth | Why |
| --- | --- | --- | --- |
| Pick a character with a portrait, a number key or Tab | On the game screen and in a chest only one who has recovered, even if they are unconscious or dead. During a character's turn the game screen gives the slot back to them. On the character screen, in houses and in conversations a portrait or a number key picks anyone. Tab skips those who are recovering, and does nothing in a conversation. On full-screen windows like the map or the rest screen nobody can be picked. The spell book stays with its owner. | On the game screen only a conscious one who has recovered, and during a character's turn it stays with them. On other screens anyone, full-screen windows like the map included. The spell book stays with its owner, and the game menu lets nobody be picked. | Looking at a pack costs nothing, and things from a chest can go into any pack. The portraits are in full view on the map and the rest screen, so they should work there too. [#3088], [#3347], [#3446] |
| Close a screen after picking a character who is recovering | In real time they stay active, and can attack right away. In turn-based mode it's the one whose turn it is. | Whoever was active before takes over again, or the next one who has recovered. In turn-based mode it's the one whose turn it is. | Rule 2. [#3347] |
| Load a save, leave turn-based mode or arrive on another map | Not checked. | A character who has recovered is active, or nobody if there is none. | Rule 2. In OpenEnroth nobody was active after a journey that everyone started while recovering, although they had recovered on the way. [#3347] |

## Where the vanilla column comes from

It was read in the code of `MM7.EXE` from the Russian release, and not tried in the game. MM6 and MM8 weren't checked,
except that MM8 has the wrong flag of Shift+click too. The addresses match the `//-----` and `@offset` markers in our
source, for the functions that have one.

| What | Address |
| --- | --- |
| Using an item | `0x4680ED`, refuses while the monsters walk and in the movement stage at `0x468107`, scrolls at `0x4685DA`, a potion's recovery at `0x468E2F` |
| The first character pays when nobody is active | `0x49184D` puts them in the slot for nobody |
| Mixing potions, using a potion on an item | `0x416196` |
| The end of an action in turn-based mode | `0x406457` |
| Keys | `0x42FC4E` |
| Attack, quick cast, spell book, rest | `0x433ECA`, `0x433D1D`, `0x43474B`, `0x433FE7` |
| Clicks in the world | `0x42213C`, with Shift at `0x42242E`, stealing at `0x4176C6` |
| Space | `0x46A334` |
| Conversations, people with one line | `0x4305DD`, `0x422546` |
| Events of doors and switches | `0x44684A` |
| Chests | `0x42041E`, needs an active character at `0x420473` |
| Portraits and number keys, Tab | `0x421D00`, `0x49387A`, full-screen windows stop a number key at `0x41B47A` |
| Closing a screen | `0x4320FD` |

[#1492]: https://github.com/OpenEnroth/OpenEnroth/issues/1492
[#3088]: https://github.com/OpenEnroth/OpenEnroth/issues/3088
[#3100]: https://github.com/OpenEnroth/OpenEnroth/issues/3100
[#3111]: https://github.com/OpenEnroth/OpenEnroth/issues/3111
[#3212]: https://github.com/OpenEnroth/OpenEnroth/issues/3212
[#3347]: https://github.com/OpenEnroth/OpenEnroth/issues/3347
[#3354]: https://github.com/OpenEnroth/OpenEnroth/issues/3354
[#3381]: https://github.com/OpenEnroth/OpenEnroth/issues/3381
[#3389]: https://github.com/OpenEnroth/OpenEnroth/issues/3389
[#3391]: https://github.com/OpenEnroth/OpenEnroth/issues/3391
[#3429]: https://github.com/OpenEnroth/OpenEnroth/issues/3429
[#3443]: https://github.com/OpenEnroth/OpenEnroth/issues/3443
[#3444]: https://github.com/OpenEnroth/OpenEnroth/issues/3444
[#3446]: https://github.com/OpenEnroth/OpenEnroth/issues/3446
