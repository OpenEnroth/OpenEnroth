# General

*NEVER* use semicolons in prose - in comments, commit messages, PR descriptions or documentation. Write two sentences instead.

Write for a reader who hasn't seen what you saw while you worked. The reader of a comment has the code next to the comment, so a comment can leave out its subject when the subject is that code, as in `Vec3f pos; // Middle of the lower edge.` The list below holds for a comment too. The reader of a commit message, a PR description, an issue, a log or error message, documentation, or a report or a question to the human has only that text. Spell out:
* What a word that points at something else stands for, like "it", "they", "this", "that", "then", "there" or "here". Such a word is fine only when the same sentence or the previous one names exactly one thing, place or time, like "after 20 seconds", that the word could stand for. In a comment, such a word can also stand for the code that the comment trails or sits right above. In "Could not rename a file to 'a' because it would not be atomic", "it" reads as the file. Write "because the rename would not be atomic".
* What you left out because you knew it. Write "goblins get +5 to fire and air resistance", not "all goblins have 5". Write "the key bindings menu closes a frame after Escape is pressed", not "the key bindings close a frame after the key".
* The exact word in place of a vague one, and the name of a thing in place of a description of that thing, when the reader knows the name. Write "always show unidentified items in green", not "always mark them". Write "for pointer stability", not "a vector could grow then, and move the running function in memory".
* What an item in a report or in a list of questions is about. "Names fetched through two getters" tells the human nothing. Say which names, which getters, what is wrong, and what you are asking.

After the deletion pass that Workflow asks for before every commit, do a reading pass, as a separate step. Read the commit message and every sentence that you added or changed in a comment, in a log or error message or in documentation, one sentence at a time. Rewrite each sentence that the reader would have to read twice or ask about. Read everything else you write the same way before you send it. You *MUST* do this.

# Workflow

You *MUST* read `HACKING.md` before doing any changes in this repo. You *MUST* follow the guidelines in `HACKING.md`, consider it a part of this document.

Build `check_style` and `check_tidy` targets to check style. You *MUST* always check style after your changes.

Build `Run_UnitTest` and `Run_GameTest_Headless_Parallel` targets to test your changes. You *MUST* always run tests after your changes. If you can't find the game data - ask the user to help you locate it, *NEVER* silently skip game tests.

*NEVER* claim anything about game data or runtime behaviour that you haven't checked. OpenEnroth targets MM6, MM7 and MM8, so a claim about the data means all three were scanned. Go the extra mile when scanning data, and say what you checked - "no shipped record does this" means MM6, MM7 and MM8 scripts were all read, and if one of them wasn't, say which.

Before every commit, do a deletion pass over the comments in the diff, as a separate step. For each added comment ask whether it describes the code or defends the change, and delete the ones that defend it. Then check what's left against the Comments section. You *MUST* do this, the human's review rounds exist for design questions, not for comment cleanup you could have caught yourself.

*NEVER* amend a commit or rewrite pushed history unless explicitly asked to. Fixes go on top as new commits with their own messages, and squashing is the human's call. The one exception is keeping up with master. When a PR branch falls behind or conflicts, rebase it onto master and push with `--force-with-lease`. *NEVER* merge master into it.

For a follow-up commit on an open PR, build and run the tests it touches, then push. The style checks, the full test suite, the review and CI run after the push. *NEVER* sit in a loop waiting for them. Launch them detached, so the human can keep working with you while they run, and report the results once they're in. A failure found later goes on top as its own commit.

The commit message is where the reasoning lives. Say what was wrong and why this is the fix, in a paragraph. Every "why" about the diff that you were tempted to put in a comment goes here instead. A "why" about the game or the platform stays in the source, see Comments.

Keep pull request descriptions short - a few sentences on what was done and how, and that's it. Two or three paragraphs at most, humans don't want to read an essay. The evidence you gathered along the way belongs in a comment on the PR if it belongs anywhere.

Start the description of every pull request you open with this line, followed by an empty one:

```
This PR was created by an agent named `$name`.
```

Put the name of your session in place of `$name`. It's the name the human sees in the list of agents. To look it up, run `claude agents --json` and find the entry whose `sessionId` equals `$CLAUDE_CODE_SESSION_ID`. Keep the line when you edit the description later. If you opened the PR, look your name up again and update the line, because your session may have been renamed.

Open every pull request as a draft. Once its review is over, see Review, mark the draft ready and put the `🤖 Human Needed` label on it. The label says the PR is waiting on a human, not on you. When you go back to work on an agent's PR, like fixing the human's comments, take the label off before you start. Put it on again when that work is done, with no review agent, style check, test run or fix of yours still going. A running CI never holds the label back. Those are the only times you put it on, so a label a human took off stays off until the end of your next round of work on the PR. *NEVER* add or remove any other label on a pull request, and *NEVER* touch the labels of a PR no agent opened.

The `🥺 Ready for Review` label means a human reviewer is done with the PR and expects no more changes on it. Check for it before you start work on a PR and again before every push to it, rebases included. On such a PR, push only what the human explicitly asked you for. For any other change, ask the human first and don't start until they say yes. After the push, the `🤖 Human Needed` rules above apply as usual, and `🥺 Ready for Review` stays on.

# Review

Every pull request you open gets a review by subagents, and nobody has to ask for it. Run it as soon as the PR is open and holds the whole change, and again after every later change to the PR, a rebase that needed edits included. *NEVER* tell a human that a PR is ready while it holds a change no review has read. When it holds one, say so.

Asked for or not, a review runs these side by side:
* The `code-review` skill on the PR, at `xhigh`. A big diff, 2000 or more lines added and removed in total, gets `max` instead. A PR that only moves code stays at `xhigh`.
* An agent on the tests, the comments, the doxygen blocks, the names, the log and error messages, the documentation and the PR description, checked against this document and `HACKING.md`. It looks for things like a test that no longer tests anything, a comment that isn't true or a sentence that the PR added or changed and that the agent had to read twice.
* An agent on the design. It questions the design decisions and the direction of the change, like duplicated logic and classes, a file, class or layer that doesn't need to exist, or a direction taken only halfway.
* When the human has pushed back on the work, in the session or in comments on the PR, or named a focus for the review, one more agent that gets the human's words. It works out what kind of problem they point at, and looks for more of that kind in the whole PR. It reads the whole PR in a later round too, where the skill and the other agents read only the latest change.

Only the first round on a PR reads all of it. Every later round, on fixes or on a later change, reads only that change, with the tests and callers of what it touches. It runs the skill when the change touches code, and an agent when it touches what that agent looks at. A change that reshapes the PR gets a full round.

The skill and the agents *NEVER* modify the working tree. Every agent's brief says so, and names the PR and the head to review.

Before fixing or reporting a finding, check that it holds. For a bug that means its scenario can happen and the consequence is real. Fix what holds up, then run a second round on the fixes and fix what holds up from that one too. *NEVER* run a third round on your own. Fixes from the second round go unread by the skill and the agents, so say in the report whether you think they need another round, and leave that call to the human. A finding that goes against a decision the human made goes into the report, not into a fix. When the human asked for a report instead of fixes, or the PR isn't yours and nobody told you to push to it, don't fix anything.

Then report to the human in the session, not in a comment on the PR. Say which head the review covered, and for each finding what you did about it and why.

# Issues

An issue you file gets an issue type and a milestone. So does an issue a user filed, when you're asked to triage it.

The type is `Bug` for something that works wrong, `Feature` for something new that players or packagers would use, and `Task` for work on the project itself, like refactoring, build, CI, tests, docs and questions.

The milestone follows the [milestone descriptions](https://github.com/OpenEnroth/OpenEnroth/milestones):
* `v0.1` takes crashes, departures from vanilla MM7, anything that stops MM7 from being completed, and what the first release needs.
* `v0.2` takes minor bugs that vanilla MM7 has too, and improvements on top of vanilla.
* `v0.3`, `v1.0` and `v1.1` take work specific to MM6, MM8 and modding.

When the issue doesn't say whether vanilla MM7 has the bug, check before choosing between `v0.1` and `v0.2`.

# Comments

The default is no comment. Write one only for what the code can't say: a non-obvious runtime or domain fact, a hidden dependency, or a value that looks wrong but isn't. Most comments in this codebase are one line, and usually trail the code they're about, match that.

The fact that a comment states has to be the one that explains the code next to the comment. On `return result->CanAct() ? result : nullptr;`, "The queue isn't sorted again right after a character went down" is true, and the reader still can't tell why the code checks `CanAct()`. "A character can be down while still in the queue" is the fact that explains the check.

A comment describes the code. It *NEVER* defends the change. A sentence about the game, the data, the platform or a library describes. A sentence about this diff defends, and so does one about what you didn't do. Delete it, it's commit message material. "Because" is fine when a fact about the world follows it.

Every sentence in a comment must say something the code, the names and the previous sentence don't. A comment that repeats the name next to it is not needed. If a call site needs a comment to be readable, fix the code instead. An enum parameter reads at the call site. A bool doesn't.

Explanations live where the logic lives. A comment about a statement is a trailing comment on that statement. A comment about a return sits at the return. A comment about a call sits at the call. The doxygen block above a function is for callers only, what it does, what goes in and what comes out, never a walkthrough of the body.

A function, class, struct, enum or table whose name doesn't say it all gets a doxygen block, with a `@param` tag for each parameter and a `@return` tag if there's a result. The text after a tag starts at column 41. A name that says it all gets nothing, `isOpen()` needs no block. A test, and the helpers next to it, get no block, a `//` line at the top of the body does the job. A comment above a declaration is a doxygen block or nothing, a `//` line you'd write there either grows into the block or moves inside the body. Existing `//----- (0x...)` offset markers stay, see `HACKING.md`. A `TODO(name)` above a declaration is fine, it says what's left to do and nothing else.

An invariant is an assert, not a comment.

Production code never narrates past bugs. A test does the opposite, its first line names the bug it guards against. "Gold piles were generated with 0 gold" is the shape. When a comment does mention a past bug, say it was a bug. "We used to keep the old buffer" reads like a choice. "This used to be a heap buffer overflow" doesn't.

# Game tests

You write game tests in code. The trace recording workflow in `HACKING.md` is for humans. A test starts with `game.startNewGame()` and builds everything it needs from there. *NEVER* add a trace or a savegame to `test/Data`. An existing trace test that desyncs after your change gets retraced, as `HACKING.md` describes. If a retrace can't fix it, or the test no longer guards its bug, rewrite it in code and delete its trace and save.

A test reproduces what a player would do and checks what a player would see:
* Reproduce the scenario from the issue, as the issue describes it. A test of something nearby that happens to break too is not a test for this issue. A second scenario is welcome as its own test, but the original one comes first.
* Act through input. Reach a house by teleporting in front of its door and pressing Space, not with `enterHouse()`. Select a character with a digit key, not with `setActiveCharacterIndex()`. Aim with the `pointMouseAt*` helpers and `hoverGuiButton()`, then click with `pressAndReleaseButton(BUTTON_LEFT)`.
* Let time pass with `game.tick()`, *NEVER* by writing to the party's playing time. A frame is 100 ms and game time runs 30 times faster, so `tick(100)` is five game minutes.
* Between inputs, tick the minimal number of times. Tick once after an input, run the test, and tick more only if it actually needs more. *NEVER* write `tick(2)` because two ticks feel like enough. A wait can carry a comment saying what the game does during it, "the swordmasters walk up and strike", but never one that only says the count is enough.
* After the last input, a few extra ticks are fine, but not required. They catch an effect that a later change to the game delays by some frames. Say in a comment what the test is waiting for, like "wait for the spell to go off".
* Check the result where the bug shows. A test that only looks a value up in a table proves nothing, go to the shop and check the greeting that played.
* A bug a player can hit gets a game test against the real game data, not a unit test with made-up data. If a fix has no symptom a player could see, ask before writing a test for it.

Observe through tapes. Create them before the action, from `tapes`, `actorTapes` and `charTapes`, and compare whole tapes with `EXPECT_EQ(tape, tape(...))`, `EXPECT_CONTAINS` or `delta()`. Don't save a value into a local before the action and compare after, and don't search engine arrays after the fact. A missing tape goes into `CommonTapeRecorder` or a `tapes.custom()` lambda. Nothing is taped until you call `test.startTaping()`. Call it right after `game.startNewGame()`, or after the last map load when a tape reads level data, because loading screen frames get taped too. Don't comment on where it sits. `test.stopTaping()` is only needed when later frames would pollute a tape.

Tape everything the scenario touches, not only the value the fix changes. The other tapes are what tell the right fix from a wrong one. When a fix lets paralyzed monsters take damage, a stoned titan next to the paralyzed one shows that it didn't make every monster take damage, and the titan taking the direct hit shows that the spell landed at all. When a script swaps two quest bits, tape both, because one bit alone would also pass on a script that ran halfway.

Pin the behavior exactly. Prefer `EXPECT_EQ` over a range when the value is deterministic, "respawns at 1 HP" is checked as 1 HP, not as "at most 2". Don't recompute game formulas in the test though. A damage roll is checked as "damage was dealt", unless the damage range is what the test is about, then check the range. Use `ASSERT_*` when the checks after it would be meaningless on failure.

Keep the test minimal. Don't set up state the bug doesn't need, like a skill nobody uses. Spawn monsters with `SPAWN_DUMMY` when they only need to stand there and take hits. A dummy is level 1 with no resistances, so it never wins a resistance roll and every spell and weapon effect lands on it. When the test is about resistance rolls, keep the monster's level and resistances and spawn it with `SPAWN_STATIONARY` alone. A spawned monster is hostile. Add `SPAWN_FRIENDLY` when the test needs a friendly one, an NPC to talk to or a peasant to steal from.

When the same check has to hold for a case that should work and a case that shouldn't, write a two-iteration loop over both in one test. Two separate concerns, or two code paths, are two tests with letter suffixes, like `Issue1262a` and `Issue1262b`.

A test is named after the issue it guards, `Issues.Issue1342`, or after the PR when there's no issue, `Prs.Pr2599`. It goes into the `GameTests_*.cpp` file whose range holds its number, sorted by number. Static helpers go at the top of the file, after the includes. The first line names the bug as a symptom, per the Comments section. For a test that guards behavior that was never broken, say how the game should work instead. For a bug that came and went inside your own unmerged PR, describe the behavior, there was no bug on master to name. No engine literals in comments, "reaches 307" means nothing to a reader.

Before you push, revert the fix and watch the test fail, then restore it. Asserts are enabled in release builds too, so a test that only fails through an assert is still a good test. Say in the PR description that you did this. The check that failed with the fix reverted gets a comment that says what the bug did at that check, unless the test's first line and the check itself already show what the bug did. The reader should see from the comment what the tape held with the bug. "With the bug we'd be in TE_MOVEMENT at this point" is the shape. "With the bug the round was already over" doesn't say what the tape held. When the test failed through a crash or an assert instead, and the first line doesn't show at which step, a comment on that step says so, as in "With the bug Tab crashed the game". A test whose first line names no bug gets no such comment.

When you need to know how the game behaves before claiming it, write a throwaway game test, run it, and delete it. Its code goes into the issue if you file one.
