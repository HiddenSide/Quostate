# LSystem
LSystem is a sequencer of `scale degree/duration` pairs that uses rules which can self-trigger or trigger other rules based on the last scale degree evaluated at the end of each rule. The musical scale can be chosen from the context menu. It can behave deterministically, but things get interesting once you introduce random note or duration events.

These random events can be constrained through 2 text inputs at the bottom of the module that act as a pool of degrees and durations. Or they can be left unconstrained (using the module logic's default limits) if their corresponding pool input is empty.

The module is monophonic and polyphonic up to 6 independent voices, each running its own randomization logic for degrees, durations, and possible paths between rules.

The module needs a clock signal at its Clock input to work. It expects 1 PPQN: one pulse per quarter note (one pulse = one beat). Every duration is expressed in pulses (see *Durations*), and the module derives its internal resolution automatically from the values you use: it subdivides each pulse into as many internal steps as the fractions in your rules and pools require. Timing is anchored to the incoming pulses themselves — every beat starts exactly on a real clock edge — so the sequence cannot drift relative to other modules clocked from the same source. Two consecutive pulses are needed before sub-beat timing is available; until then only the first step of each beat fires. If a pulse arrives later than expected, the module holds its current state (pitch and gate freeze) instead of running on, exactly as when the clock stops.

Up to 7 rules can be added in their respective text fields.
Each rule field accepts up to 50 characters.
A rule field beginning with `--` is ignored.

If a currently active rule is modified or rewritten, its new content (the degrees, durations, repetitions, and routing) won't take effect until that rule finishes playing as it was originally written — including all of its repetitions. The engine keeps playing the old copy to its end, so editing never interrupts the current phrasing. This lets you edit rules without stopping playback.

An edit has a second, independent effect whenever it changes the module's internal resolution (for example, adding a fractional duration to a rule or to a random pool). Everything a rule will play — including random values from `r`/pools and `=T` fills — is decided when the rule is first expanded, for all of its `*N` repetitions at once. Queued events are therefore frozen: nothing you hear changes until the next time that rule is expanded again. The internal timing grid itself is switched in at the next clock pulse, and the steps already queued are re-scaled in exact proportion so they keep their musical length. This is bookkeeping to stay locked to the clock — it is not audible by itself. It only matters once new content is expanded under the new grid: the next time the edited rule is entered, or a new random draw from the edited pool. So in practice both effects of an edit — the new content and the new resolution — are first heard the next time the edited rule is played. A rule entry is confirmed with Enter or when the text field loses focus. Focus is shown as a yellow highlight on the horizontal title bar of each rule. This bar turns red if the entered or modified rule contains a syntax error. It turns green whenever the module's first channel plays that rule.

The simplest format for specifying a rule is:
Initiator (degree,duration), the pair of characters `->`, and the sequence in the form of degree,duration [space] degree,duration [space] degree,duration...

## An example using only the first rule field:

`1,1-> 1,1 3,1/2 5,3 7,4`

Whatever comes before `->` is not sequenced, it's used to label whether this rule can be picked by another one. What comes after is the sequence. In this case: the first scale degree with a duration of 1 beat, the third with a duration of 1/2 beat, the fifth with a duration of 3 beats, and the seventh with a duration of 4 beats. Since the last degree was 7, if no rule is found with that degree as its initiator, this rule will repeat indefinitely.

Let's add a second rule to the example, in the second text field (or any other), which together with the first would look like:

`(Rule 1:) 1,1-> 1,1 3,1/2 5,3 7,4`

`(Rule 2:) 7,1-> 5,1 1,1`

Now, since the final degree of the first rule matches the initiator degree of Rule 2, the sequence will continue into Rule 2 once the duration of the last degree (4, in this case) ends.

Notice in the example that the duration of the last degree of Rule 1 and the duration of the initiator of Rule 2 are not the same, but the degree number takes priority, and if two target rules share the same initiator degree, they're disambiguated by duration. If two or more target rules have the exact same initiator (same degree AND same duration), a round robin is applied in row order, top to bottom.

A rule whose last degree number isn't defined as the initiator of any other rule will jump to the first rule or to a random one (available as an option in the context menu).

Rule matching order:

1. Exact match: same degree and same duration.
2. If no exact match exists, the engine looks for rules with the same degree and selects the one whose initiator duration is closest to the last evaluated duration.
3. If two or more rules are equally close, the topmost rule wins.
4. If no rule has the same degree, the fallback option is applied (**If a note has no rule...** in context menu).


## Using `r` (random), `k` (last random value) and `l` (last random value from a list):
The character `r` can be used to specify a random value at any step of a rule: in the degree, the duration, or both at once. Every time `r` is evaluated, it takes a random value between predefined limits in the module's engine, if the corresponding pool is empty. Otherwise, it randomly picks one of the values specified in the pool. The two `r` pool fields accept up to 24 characters each.

A character that complements `r` is `k`. When `k` is used in the degree, duration, or both, it takes the last value that `r` produced in that respective field — in the same rule or any previously executed rule — or defaults to 1 if `r` was never evaluated. Here:

`1,1-> r,r k,k`

`k` will repeat, in the second step, both the degree and the duration that were randomly selected in the first step.

The character `l` returns the last value chosen from a `<...>` list, in the corresponding field. If used as a degree, it recalls the last list degree. If used as a duration, it recalls the last list duration. It can also be used inside `<...>` lists.
If no list has been evaluated yet, `l` defaults to degree 1 and duration 1.	

## Adding and subtracting degrees (`+` and `-`) and octaves:
An integer can be added to or subtracted from a degree (or from a list of degrees, explained further below) to raise or lower it. If the result of that operation goes past one end of the limits (set from the context menu), the value wraps around to the opposite end (like a cyclic counter), continuing from there instead of stopping at the limit.

An interesting use of these operators is combining them with `k`, to get a degree that's different from, but relative to, the last random degree evaluated. Example:

`1,1-> r,1 k+5,1 -3,1`

It's worth clarifying here that the `-` sign in -3 (third step) doesn't refer to a subtraction performed on each repetition, but to picking the degree one octave lower on the scale. Higher octaves are reached with degrees higher than the scale's last degree.

## Repeating rules with the `*` operator:
Before evaluating its next target rule, a rule can repeat itself using the `*` character together with a number n of repetitions (no space between them, like this: `*n`), specified at the end of the rule. Example:

`1,1-> 1,1 5,1 *4`

This rule will repeat 4 times before evaluating the possible target of its last degree.

**Only one `*n` operator is allowed per rule.** Using more than one in the same rule (e.g. `1,1-> 1,1 *2 2,1 *4`) is rejected as a syntax error, rather than silently letting the last one override the earlier one.

When using more than one repetition in a rule, the results of the `+` and `-` operations are preserved across repeats. Example:

`1,1-> 1,1 1+1,1 *4`

This rule will sequence, with a duration of 1 beat each, the degrees 1 > 2 > 1 > 3 > 1 > 4 > 1 > 5 before repeating again or jumping to another rule.

The maximum repetition count is 256.

## Weighted random list:
A list of degree (or duration) numbers enclosed between `<` and `>` can be specified at any step of a rule. Example:

`3,1-> 1,1 <3,5,7,-3>,1`

This will pick, with equal probability, one of those 4 degrees on every execution of the rule. In this case the duration for the chosen degree is always 1, but you could also write:

`3,1-> 1,1 <3,5,7,-3>,<1,2>`

Here every degree or duration number has equal probability of being chosen, i.e. a weight of 1. If you want one or more degrees to have a higher chance of being picked, you can use the `:` character followed by a weight number next to the values you want to adjust. Weights must be positive numbers. Higher weight means higher probability. Example:	

`3,1-> <r:0.25,5,7,k:2>,<1,2:0.5>`

Note that both `r` (random degree or duration) and `k` (last `r` evaluated for degree or duration) can be used inside these lists.

## Random pool for r (Degrees):
In this input (located below the seventh and last rule field) you can enter a comma-separated list of numbers. Every time `r` is evaluated in the degree of a step, it will randomly pick a value from this list. This list is completely independent from the `<>` lists that can be entered inside individual steps.
Weights can also be assigned to one or more values here: `1:9,2:7,4:1`

## Random pool for r (Durations):
This input is similar and located next to Random pool for r (Degrees). These are the values `r` can take when specified in the duration of a step.

## Using the `^` operator (Glide):
As you may have noticed, every step of a rule is separated from the next by a space. That space can be replaced with the `^` character whenever you want. This means the step to the left of `^` will glide — a linear pitch slide from its own degree toward the pitch of the step to its right. The glide's target step is left unaffected by it, unless that target is itself the start of another glide. The glide's duration equals the duration of the step that starts it. The glide has no effect if either the origin step or the target step is a silence (`s`).

Glide is implemented as a stepped pitch slide: the V/Oct output moves once per internal step. Its resolution adapts automatically: whenever a glide is present the module uses at least 16 internal steps per pulse, and it increases that resolution (up to 96) when a wide jump over a short duration would otherwise be heard as audible stairs — aiming for roughly 25 cents or less per step, based on the interval size, the step's duration, and the current scale. It is linear over the step duration, but not sample-accurate.

The `^` must sit directly against the step it modifies, with no space in between, in order to work. A space is fine on the other side, between `^` and the target step.

## Silences with the `s` character. Gate and V/Oct outputs:
Every step of a rule sends the voltage corresponding to its degree to the module's V/Oct output, along with a gate that stays high until its specified duration ends. At the exact instant the next step begins, the gate is briefly deactivated for a very short time, to retrigger envelopes or any module connected to the Gate output that needs it.

A step can be silenced by using the `s` character in place of the degree. This deactivates the Gate output for the duration of that step: `1,1-> 1,1 s,2 3,1`.

`s` can also be used as an initiator, allowing a rule to be triggered after a silence.

## Completing durations with `=`

A duration can be written as `=T` to automatically complete the accumulated time of the current repetition until the nearest multiple of `T`.

Example:

`1,1 -> r,1/2 r,3 5,=4`

If the previous steps sum `3.5`, the last step lasts `0.5`, completing the repetition to `4`.  
If the previous steps sum `5`, the last step lasts `3`, completing the repetition to the next multiple, `8`.

`=` accepts the same duration formats as normal durations: `1`, `0.5`, `1/2`, `3/4`, etc.

When used with `*N`, `=T` is applied independently to each repetition. For example:

`1,1 -> r,1/4 r,1/4 1,=1 *4`

Each repetition will complete to `1` beat.

If the accumulated time is already exactly a multiple of `T`, the step is kept as a one-subpulse routing step. If its degree is a note, it is silent; if it is `s`, it behaves as a one-subpulse rest.

`=T` can only be used in the production side of a rule, after `->`. It cannot be used as an initiator duration or inside `<...>` lists.



## Eor (End of Rule) and Rule (Rule number) outputs:
The Eor output fires a single trigger only when the whole rule finishes playing — including all of its repetitions if it uses the `*n` operator, which count as a single block, not one pulse per repetition.

The Rule output sends a stepped voltage from 0 to 10V according to which rule is currently active, in steps of 10/6 ≈ 1.667V, with 0V being the first rule and 10V the seventh and last.

Good moment to remember that every output of the module is independent per channel in polyphonic mode.

## Run and Reset buttons, Run Toggle, Reset, and Eval inputs:
The Run button stops or starts the module's sequence, shown by a light on that button.
The Run Toggle input flips the Run button's state every time it receives a trigger.
The Reset button, and its corresponding input, restart the sequence of every channel back to the first rule (or immediately to the rule selected on `Eval` if connected in Rule Select mode).
You can specify from the context menu whether a reset is applied every time the sequence is started with the Run button or the Run Toggle input.

### Eval Input:
The Eval input allows external control over rule sequencing and transitions. Its behavior is configured from the context menu (Eval input mode):

**Rule select (0-10V CV)**: (Default) Accepts a 0 to 10V control voltage mapped 1:1 with 
the Rule output (0V = Rule 1... 10V = Rule 7. If the voltage is negative (-1V or less) this input has no effect).  

During normal playback, transitions are queued: when the currently active rule finishes (EOR), it jumps to the selected target rule instead of evaluating its normal exit degree.
 
If a trigger arrives at the Reset input while Eval is connected, it performs an immediate hard jump directly to step 1 of the target rule.

**Loop / Hold rule (Gate)**: While a high gate (>2V) is held at the Eval input, the currently active rule repeats in an infinite loop. When the gate goes low (0V), normal L-system evaluation resumes at the end of the rule.

**Advance on trigger (Trigger)**: The module loops the active rule until a trigger pulse is received at Eval, at which point the next rule transition is evaluated.

If the Eval input receives a polyphonic signal, each channel can use its own Eval voltage. If it receives a monophonic signal, the first channel is used for all voices.

## Durations: allowed values and limits.
Time unit: one clock pulse. A duration of `1` lasts exactly one incoming pulse; `1/2` half a pulse; `2` two pulses. Two accepted formats, in any step, initiator, `<>` list, or pool:
Plain number (integer or decimal): represents a number of pulses (or fractions of one). 1 = one pulse, 2 = two pulses, 0.5 = half a pulse.
Fraction N/D (both unsigned integers): 1/2 = half a pulse, 3/4 = three quarters of a pulse, 1/8 = one eighth of a pulse.

Internally the module converts every duration to whole subpulses: it chooses a common subdivision per pulse equal to the least common multiple of all denominators used across rules and pools (capped at 96). Integer durations and typical fractions (1/2, 1/4, 1/3, 3/4, ...) map exactly onto that grid. Denominators above the cap are rounded to the closest representable value, and any value that would round to less than 1 subpulse is rounded up to 1 (the smallest possible duration).
Maximum limit: 1,000,000 subpulses.
These same format rules and limits apply exactly the same way to the values entered in the duration pool.

Duration `0` works as a routing/skip marker. 
If a step with duration `0` is not the very last step of the rule, it is omitted.
If it is the very last step, it is kept as a silent routing step so its degree can still select the next rule. This step is consumed instantly without consuming a tick, so it does not affect timing or phase.

If `0` is used in the initiator of a rule, it becomes 1 subpulse.

## Context Menu Options:

**Polyphony channels**: Allows selecting from 1 channel (default) up to 6 independent channels for the V/Oct, Gate, Rule, and Eor outputs.

**Reset when starting playback**: Resets the module whenever playback is started by the Run Toggle input or the Run button. Enabled by default.

**If a note has no rule...** Selects between jumping to the first rule (default) or jumping to a random one when the last degree of a rule has no targets in the initiators.

**Eval input mode**: Selects how the `Eval` input behaves: `Rule select (0-10V CV)` (queued or instant jump), `Loop / Hold rule (Gate)` (gate repeat), or `Advance on trigger (Trigger)` (stepped transitions).

**Autoreset after steps**: Options to automatically reset the module after a certain number of beats. The count follows the incoming clock pulses (one step = one pulse), so the restart always lands exactly on a beat, with the same timing as a manual Reset. Selectable options: Off (default), 8, 16, 32, or 64 beats.

**Scale**: Allows selecting the scale to which the rule degrees will be quantized. Natural major scale by default.

**Root note**: Allows selecting the root note or tonic of the scale. C by default.

**Random degree range(r)**: Allows selecting from various predefined limits within which `r` will pick its value if the [Random pool for r(Degrees)] input is empty. Also applies limits to the `'+'` and `-` operators. `-8 to 16` by default.

**Randomize rules style**: Selects the generative profile used when generating rules with "Randomize Rules". *Melodic* favors singable contours (mostly stepwise motion, chord tones on phrase starts, a shared rhythmic cell per rule). *Acid/Techno* builds hypnotic loops around each rule's home degree, with weighted exits that keep rules chained to each other and bar-length completion via `=`. *Ambient* generates sparse, long gestures. *Complex Chaos* maximizes branching, random values, and rule hopping.

**Randomize rules**: Randomizes all rules according to the chosen style. Each press draws a new random seed unless a seed has been entered manually (edit the seed field to pin a specific randomization, clear it to go back to random seeds). e.g. (28222394, myseq1, etc.)
Randomize Rules also generates the two `r` candidate pools according to the selected style.

## Limitations, tips, and notes:

The accepted rule format can be fairly cryptic, hard to read, or feel limited in space and rule count. Consider this an experimental module with plenty of room for improvement — even so, we think you can get some very interesting results out of it if the rules are programmed well.

You can use more than one space if you like, to separate a rule's steps from each other — but the glide operator needs to sit immediately after the step it modifies in order to work.

Two or more channels of a polyphonic sequence will follow the same path unless they diverge from each other through the different random degree and duration evaluations. Sometimes it's not desirable for a polyphonic oscillator to receive the exact same thing on every channel — for that reason it can be worth splitting the channels at the output stage, to send them to different destinations or spread them across the stereo field.

The RULE output produces a voltage from 0 to 10 depending on which rule (1 through 7) is currently playing for each channel. This can be useful for driving the step-selection input of some other sequencer (like Bogaudio's ADDR-SEQ), scaling it and using it as V/Oct, comparing it against a value to trigger different events, and so on.

Don't forget the system's cut/copy/paste and selection functions, available in each rule's context menu. It can be handy to have a module like VCV's NOTES nearby while you experiment with different rules. You could also use a module like Stoermelder's 8FACE to set up and sequence different pages of rules.

There is currently no option to change the gate's duration, either as a fixed value or relative to the step's duration — but other modules connected to the Gate output could be used to reshape the gate's timing or turn it into a trigger.

## Quick reference of example rules:

**`1,1-> 1,2 -2,1/2 <1,3>,1 <1,3>,<1,2> r,r k+1,k`**

`1,1` = Initiator: (Degree 1. Duration 1).

`->` = Separator (Initiator -> Sequence).

`1,2` = Step (Degree 1. Duration 2).

`' '` = A space separates steps.

`-2,1/2` = Step (Degree -2. Duration 1/2, as a fraction).

`<1,3>,1` = Step (List format: Degree 1 or 3. Duration 1).

`<1,3>,<1,2>` = Step (Degree 1 or 3. Duration 1 or 2).

`r,r` = Step with random degree and duration, drawn from the pool (if not empty) or unconstrained.

`k+1,k` = Step (Last r degree, increased by 1. Last r duration. (+ and - are not allowed for durations)).


**`2,1-> <1,2:5,3:2>,1 2+2,1 5,2^0,1 s,2 *4`**


`<1,2:5,3:2>,1` = Step (Weighted list: Degree 1, 2, or 3. Duration 1). Higher weight = higher probability.

`2+2,1` = Step (Degree 2 increases by 2 on each repetition. Duration 1).

`5,2` = Step (Degree 5. Duration 2).

`^` = Replaces the space separator and applies a glide from the degree of the step on its left toward the degree of the step on its right, over the duration of the step on its left.

`0,1` = Step (Degree 0. Duration 1). Not affected by the preceding glide.

`s,2` = Step (Silence. Duration 2).

`*4` = Number of repetitions for the rule (4).
