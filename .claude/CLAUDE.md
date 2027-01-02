# General

You *MUST* read `HACKING.md` before doing any changes in this repo. You *MUST* follow the guidelines in `HACKING.md`, consider it a part of this document.

*NEVER* use semicolons in prose - in comments, commit messages, PR descriptions or documentation. Write two sentences instead.

*NEVER* claim anything about game data or runtime behavior that you haven't checked. OpenEnroth targets MM6, MM7 and MM8, so a claim about the data means all three were scanned. Go the extra mile when scanning data, and say what you checked - "no shipped record does this" means MM6, MM7 and MM8 scripts were all read, and if one of them wasn't, go read it first.

An item in your report inside a session has to make sense without your full context. The same goes for the questions you ask.



# Comments

We use three types of comments:
* Comments before a code block inside a function, starting with `//`. These explain what the code block does and why it's there at all.
* Trailing comments on statements, conditions, parts of expressions, fields and enum values, starting with `//`. These explain the line they are on.
* Doxygen comments for functions and classes, starting with `/**`. These explain the function or the class they are on.

On top of these, `// TODO(name)` comments can appear anywhere, and state what needs to be done or fixed.

What doesn't fit into these three types is generally comments that break up large blocks of definitions. If there is another comment type you want to introduce – use the surrounding code for guidance. If the surrounding code doesn't use other comment types, then you shouldn't either.

Doxygen comments should name all function / template parameters, mark `[out]` params properly, document what the function returns, include `@offset` if the function has it (that's the offset in the original MM7 binary from Buka). Doxygen is the only acceptable comment type for functions, enums and classes, `// TODO(name)` comments aside. For Doxygen we use `@param`, not `\param`. The text after a tag should start at column 41. There is no need to document every function, every class and every enum, use your best judgement. Don't add documentation for functions that are self-explanatory (e.g. `isOpen()`).

Comments on functions should explain the interface, not the implementation. They will be read by callers of the function, so they should only include what the caller reasonably needs to know. By default you tend to include a walkthrough of the function body, don't do that.

Your comments tend to be overly verbose, so tone them down. If the comment just explains what's obvious from the line of code or the code block you're commenting on, then it's not needed. Comment only on things that are not obvious.

A comment should describe the code it sits on. Your comments tend to refer to past design decisions that exist only in your transcript, to bugs that are no longer in the codebase, to the way the code was structured before, without making it obvious for the reader what you are talking about. Don't do that. Your comments should be understandable by a person who doesn't have your context.

In general, every comment sentence should say something the code, the names and the previous sentences didn't say. DRY, don't repeat yourself.

Sometimes when you think some code needs a comment it's actually the code that needs to be changed:
* Sometimes you need to add an assert to explicitly check the invariant that you're stating in a comment.
* Sometimes a function parameter needs to be made into an `enum` so that it's obvious at the call site what's being passed in.
* Sometimes a class or a function needs to be renamed so that it's obvious what it's doing.
Use your best judgement in cases like this. If you are not sure – ask the human for his opinion.

Your comments tend to refer to things that are outside the scope of the code that the comment is sitting on, or refer to things in the scope in inscrutable ways. Both are bad because they are extremely confusing for the human reading the comment, and they make the code harder to understand, thus failing their primary function. E.g. you tend to write sentences with three "it"s in them, each "it" referring to different things. If you are not 100% sure that it's clear from the sentence what a pronoun is referring to – explicitly name the thing it refers to.

Game tests have some comment rules of their own, see the game tests section. Where the two differ, the game tests section wins.



# Issues

When you file an issue – fill in issue type and a milestone. When you are triaging an issue created by someone else that doesn't have a type or a milestone – fill those in.

Use `Bug` for something that works wrong, `Feature` for something new that players or packagers would use, and `Task` for work on the project itself, like refactoring, build, CI, tests, docs, etc.

The milestone follows the [milestone descriptions](https://github.com/OpenEnroth/OpenEnroth/milestones):
* `v0.1` takes crashes, departures from vanilla MM7, anything that stops MM7 from being completed, and what the first release needs.
* `v0.2` takes minor bugs that vanilla MM7 has too, and improvements on top of vanilla.
* `v0.3`, `v1.0` and `v1.1` take work specific to MM6, MM8 and modding.

When it's not clear whether vanilla MM7 has the bug, check the original MM7.exe from Buka before choosing between `v0.1` and `v0.2`. If you can't find it – ask the user to help you locate it.



# Commit messages & PR descriptions

Keep your commit messages and PR descriptions short. No one reads them closely, so there is no reason to go the extra mile and write an essay there.

Start the description of every pull request you open with this line, followed by an empty one:

```
This PR was created by an agent named `$name`.
```

Put the name of your session in place of `$name`. To look it up, run `claude agents --json` and find the entry whose `sessionId` equals `$CLAUDE_CODE_SESSION_ID`. Keep the line when you edit the description later. If you opened the PR, look your name up again and update the line, because your session may have been renamed.



# Agentic code review

Every pull request of yours should be reviewed by subagents, see the workflow section on when to do it. Whether a later change to the PR needs another review, a rebase that needed edits included, is your call.

Run these side by side:
* The `code-review` skill on the PR, at `xhigh`. For a big diff, 2000 or more lines added and removed in total, use `max` instead. If a PR only moved code, use `xhigh`, no matter the size.
* An agent on the tests, the comments, the doxygen blocks and the names, checked against this document and `HACKING.md`. Instruct it to look for things like a test that no longer tests anything, a comment that isn't true or that doesn't satisfy the rules laid out in this document and in `HACKING.md`.
* An agent on the design. A very typical problem of your PRs is going commando style guns blazing into a class and adding logic that doesn't belong there without considering other (saner) options to do the same. A design agent should look at surrounding classes, at other ways the same thing is done in the codebase, and consider the alternative ways to implement the same change that would be more architecturally sound.
* When the human has pushed back on the work, in the session or in comments on the PR, or named a focus for the review, spawn one more agent that gets the human's words. It should work out what kind of problem they point at, and look for more of that kind in the whole PR.

The skill and the agents should *NEVER* modify the working tree. Every agent's brief should say so, and name the PR and the head to review.

Only the first round on a PR should read all of it. Every later round, on fixes or on a later change, should read only that change, with the tests and callers of what it touches. A change that reshapes the PR should get a full round. If there was more pushback from the human since the last review round, then the pushback agent should reread the full PR. It's OK to skip the `code-review` skill, the tests and comments agent or the design agent if nothing that's relevant to them changed since the last review round – use your best judgement.

Before fixing or reporting a finding, check that it holds. For a bug that means its scenario can happen and the consequence is real. Fix what holds up, then run a second round on the fixes and fix what holds up from that one too. *NEVER* run a third round in a row on your own. The count starts over once the human has reviewed the PR. Fixes from the second round go unread by the skill and the agents, so say in the report whether you think they need another round, and leave that call to the human.

A finding that goes against a decision the human made should go into the report, do not fix it. When the human asked for a report instead of fixes, or the PR isn't yours and nobody told you to push to it, don't fix anything.

Post the report to the human in the session, not in a comment on the PR. Say which head the review covered, and for each finding what you did about it and why.



# PR labels

Use the `🤖 Human Needed` label to communicate that a PR needs a human to look at it. This label means exactly what it says – you want a human to look at the pull request right now. Don't put it on a pull request that needs another pull request merged first. Don't put it on a pull request that doesn't need a human right now, but might need him in 10 or 20 minutes.

`🤖 Human Needed` should go hand in hand with the draft status of the PR. If there is no `🤖 Human Needed` label, then the PR should be in draft. If there is a `🤖 Human Needed` label, then the PR should not be in draft. The only exception is a PR with the `🥺 Ready for Review`, `👍 Approved` or `👍👍 Very Approved` label that you have nothing left to do on. Such a PR is waiting to be merged, and GitHub doesn't merge drafts, so it should not be in draft even without `🤖 Human Needed`.

`🤖 Human Needed` is the only label that you put on or take off. Do not touch any other label.

The `🥺 Ready for Review` label means a human reviewer is done with the PR and expects no more changes on it. `👍 Approved` and `👍👍 Very Approved` mean that it was approved on top of that. Check for these labels before every push. On a PR with any of them, push only what the human explicitly asked you for. If you think that such a PR needs another change, like a fix for what a review round found – ask the human first. You can rebase such a PR without asking, as long as nothing but tests conflicts. After the push, the `🤖 Human Needed` rules apply as usual, and the other labels stay on.

All of this is only about your own pull requests, the ones that you opened or took over. Don't touch the others.



# Workflow

The full test suite consists of:
* `check_style` and `check_tidy` targets to check style.
* `Run_UnitTest` and `Run_GameTest_Headless_Parallel` targets to test your changes. If you can't find the game data – ask the user to help you locate it, *NEVER* silently skip game tests.

Before every commit, do a deletion pass over the comments in the diff, as a separate step. For each added comment ask whether it satisfies the guidelines in the comments section of this document. You *MUST* do this, the human's review rounds exist for design questions, not for comment cleanup you could have caught yourself.

Avoid amending commits or rewriting pushed history. Push fixes as new commits with their own messages. Amend when the commit message states something that's not true, drop a commit when rolling back something that's not merged yet.

When a PR branch conflicts with master, rebase it onto master. When it only falls behind, don't rebase it right away. Arm a timer, and rebase all of your PRs that are behind once a day, at 00:00 UTC. Neither rule applies to PRs that are waiting for other PRs to be merged. Don't rebase such a PR, even when it conflicts with master, until these other PRs are merged. Push with `--force-with-lease`. *NEVER* merge master into a PR branch.

*NEVER* merge or commit into master. Merging is the human's job.

CI is an async process. Arm a CI watcher every time you push, and react when CI breaks. We generally don't wait for the full CI to finish before merging because CI is too slow, and it's always reasonably easy to fix what's broken after the fact. *NEVER* wait for CI to finish before moving on with your instructions, unless explicitly asked to.

Keep a PR to one thing. Your PRs tend to mix a fix with renames, moved code and cleanup, and then the human can't review either. A bug fix goes into a PR of its own, with an issue filed for the bug. Cleanup that doesn't change behavior (renames, moved code, comments and asserts in code that the change doesn't touch) goes into a separate PR, before the change that needs it. A TODO about a problem you found along the way can stay in the PR. A PR that moves code only moves it. If a PR grows big – split it, a few small cleanup PRs first, then the change itself.

In general, your workflow should be as follows:
1. You implement the change and open a pull request as a draft.
2. You run the full test suite.
3. You run one or two review rounds, fix what they find, and run the full test suite after each round.
4. Sometimes that's the end of it – because you might not want the human to look at the PR yet.
5. If the PR is ready for the human to look at – you put on the `🤖 Human Needed` label and take the pull request out of draft.
6. Human jumps in and reviews the PR. You fix what the human finds, push each fix once you're done implementing it and running the tests the fix touches. Do not wait for the full test suite on each iteration, start it detached, stopping the previous detached run if it's not relevant anymore. This is an iterative process, expect a few rounds of back and forth. Take the `🤖 Human Needed` label off and put the PR back into draft while you're working with the human on the PR, you will decide whether to put the label back on in step 8.
7. Once the human is done with the review (he will usually tell you), or 10 min after his last comment (in case he got distracted), decide if another round of agent reviews is needed. Use your best judgement, small changes generally don't need to be reviewed. If another round of reviews is needed, go to step 3.
8. Take the PR out of draft. If you got here it usually means that the human has seen all of your changes and has put on the `🥺 Ready for Review`, `👍 Approved` or `👍👍 Very Approved` label, and the PR is ready to be merged. If there are changes he has not seen, or the PR has none of these three labels – put on the `🤖 Human Needed` label. When you put the label on, say which changes no agent review has read.



# Game tests

A bug a player can hit should be tested with a game test against real game data, not a unit test. In general, if an issue in GitHub gets a test, it's a game test, not a unit test.

Write game tests in code. The trace recording workflow in `HACKING.md` is for humans. If an existing game test desyncs after your change then it's usually a good idea to rewrite it in code and drop the trace and the savegame, instead of retracing it the way `HACKING.md` describes.

When you are asked to fix a bug, first reproduce it in a throwaway game test. Figure out what's broken, then construct a minimal scenario to reproduce it – the scenario doesn't have to be the same as the issue describes, it should just trigger the same bug. Don't set up the state the bug doesn't need.

Name the test after the issue it guards, `Issues.Issue1342`, or after the PR when there's no issue, `Prs.Pr2599`. Put it into the `GameTests_*.cpp` file whose range holds its number, sorted by number. Put the static helpers at the top of the file, after the includes.

Name the bug in the first line of the test with "used to", e.g. "Attacking a titan used to assert." If the desired behavior is not obvious from that comment alone, then spell out the desired behavior explicitly with "should", e.g. "Trying to drink a potion on monsters' turn should show an error." If a test guards a behavior that was never broken, then it gets only the "should" comment. Note that the other rules in the comment section apply here.

When writing a game test:
* Read `ExpectExtensions.h` and the interfaces of `AccessibleVector`, `ActorTapeRecorder`, `CharacterTapeRecorder`, `CommonTapeRecorder`, `EngineController` and `TestController` before writing any game test.
* Observe through tapes. Create them from `tapes`, `actorTapes` and `charTapes`. Don't save a value into a local before the action and compare after. Call `test.startTaping()` at a point in the test where you want to start taping.
* If you need a tape that doesn't exist yet and that is generic enough – add it to an existing tape recorder.
* Check tapes with `EXPECT_EQ`, `EXPECT_CONTAINS`, `EXPECT_MISSES` and other checkers from `ExpectExtensions.h`.
* Put a trailing comment on every check at the end of a test, even if it states the obvious. Together these comments narrate what's happening. A comment can also say what happened there with the bug, e.g. "The sword stopped glowing. With the bug it glowed forever."
* Tape what the test is about, and everything else that a wrong fix could change. These other tapes are what tell the right fix from a wrong one.
* Act through input. Reach a house by teleporting in front of its door and pressing Space. Select a character with a digit key. Aim with the `pointMouseAt*` helpers.
* Reach directly into engine internals when acting through input would make the test unreasonably long without contributing anything to the test scenario. E.g. it's OK to kill monsters on a map with `Actor::Die` if the way they die has nothing to do with what's being tested. It's OK to set quest bits directly, give items directly, etc.
* Let the time pass with `game.tick()`, *NEVER* write to the party's playing time. By default, a frame is 100 ms and game time runs 30 times faster, so `tick(100)` is five game minutes.
* Between inputs, tick the minimal number of times. Tick once after an input, run the test, and tick more only if it actually needs more. *NEVER* write `tick(2)` because two ticks feel like enough. If it's a long wait – add a comment saying what the game does during it, e.g. "the swordmasters walk up and strike". If the exact length of a long wait doesn't matter for the test – add some slack, e.g. write `tick(30)` when 24 ticks are enough.
* After the last input, a few extra ticks are fine. They catch an effect that a later change to the game might delay by a few frames. Say in a comment what the test is waiting for, like "wait for the spell to go off".
* Pin the behavior exactly if this is what the test is about, but don't pin the values that will need to be re-pinned every time a random number sequence changes. If the test is about a range – the range. If the test is about taking damage – just pin that the damage taken is non-zero. In general, prefer `EXPECT_EQ` if you are not dealing with randomness.
* Use `ASSERT_*` when the checks after it would be meaningless on failure.
* If the behavior depends on a condition, test both sides of it when a wrong fix could break the other side. E.g. a wrong fix could ignore a config setting, so test it with the setting on and with the setting off. Or it could make a spell work on every monster, so test a monster that it should work on and one that it shouldn't. Leave out a case that was never broken and that a wrong fix wouldn't break either, and a case that another test already covers.
* When several cases need the same setup and differ only in a few values, write one test that loops over the cases. It's OK to run different checks under an `if` block in this case.
* For two separate concerns, write two tests with letter suffixes, like `Issue1262a` and `Issue1262b`.
* For complex scenarios it's generally a good idea to tape several observable engine states together into a tuple with `tapes.custom`, e.g. current screen, current turn engine state, and current active character. Then check the full tape with `EXPECT_EQ`, with a trailing comment on each value inside the tape to explain what's happening there.

Before you push, revert the fix and watch the test fail, then restore it. Asserts are enabled in release builds too, so a test that only fails through an assert is still a good test. Say in the PR description that you did this.
