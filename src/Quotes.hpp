// ============================================================================
//  QUOTES.HPP  -  EVERY MESSAGE THE MOD CAN SHOW LIVES IN THIS FILE
// ============================================================================
//
//  HOW TO EDIT:
//   * Each list below is a plain std::vector<std::string>.
//   * One quote = one line wrapped in "double quotes" followed by a comma.
//   * To ADD a quote: copy any line, paste it, change the text.
//   * To REMOVE a quote: delete its line.
//   * Lists can be any length (even 1). Empty lists show nothing.
//   * Rebuild the mod after editing.
//
//  RULES FOR THE TEXT:
//   * Use plain ASCII only. GD's bigFont.fnt has no glyphs for fancy
//     characters (curly quotes, em dashes, emoji) and they will not render.
//   * To put a double quote inside a quote, write \"  (backslash first).
//   * Very long quotes are wrapped and shrunk automatically, but shorter
//     reads better on screen.
//
//  The roast lines are intentionally generic ("the pros", "a top player").
//  Keep them friendly banter. If you add names, keep it affectionate.
// ============================================================================

#pragma once

#include <string>
#include <vector>

namespace quotes {

// ----------------------------------------------------------------------------
//  10% MILESTONE  (shown when you first reach 10% in an attempt)
// ----------------------------------------------------------------------------
inline const std::vector<std::string> MILESTONE_10 = {
    "10% down! Every top player started with a run just like this one.",
    "Ten percent. The pros call it a warm-up. You can call it a good start.",
    "Breathe, relax your hands, and keep clicking. The level isn't going anywhere.",
    "A demon beater once said 'just stay calm'. They were lying. Stay calm anyway.",
    "Somewhere a Top 1 player just beat this in their sleep. Do not look at them.",
    "Strong start! Don't tell the next 90% how nervous you are.",
    "Every attempt counts, even the ones that end at 11%.",
    "Pros: 'This part is free.' Also pros: 'Why did I die here?' Keep going!",
    "10%! Clicks first, panic later.",
    "The easy part is over. Wait, was there an easy part?",
};

// ----------------------------------------------------------------------------
//  25% MILESTONE  (shown when you first reach 25% in an attempt)
// ----------------------------------------------------------------------------
inline const std::vector<std::string> MILESTONE_25 = {
    "A quarter of the way there! Even the pros get a little sweaty here.",
    "25%: the point where hope gets a little too confident. Stay humble!",
    "Your fingers know more than your brain does. Trust them.",
    "Pros make it look easy because they died here 3,000 times in private.",
    "A top player is probably practicing this exact part for fun. Weirdos.",
    "25% reached. Remember to blink.",
    "One quarter done. Pros call it 'the warm-up'. Pros are also not to be trusted.",
    "Believe in the process. And in your keyboard. Mostly your keyboard.",
    "Nice! That's further than the version of you from five minutes ago.",
    "A famous demon beater says it's all about consistency. Annoying, but true.",
};

// ----------------------------------------------------------------------------
//  50% MILESTONE  (shown when you first reach 50% in an attempt)
// ----------------------------------------------------------------------------
inline const std::vector<std::string> MILESTONE_50 = {
    "HALFWAY! Do not think about it. Do not think about it. Do not think...",
    "50% is where legends are made and keyboards get blamed.",
    "Half the level, all of the pressure. You have got this!",
    "Even the top players get shaky hands around here. Shake and keep clicking.",
    "Halfway there. A pro just yawned somewhere. Make them stop yawning.",
    "Fifty percent! Your heartbeat is now louder than the soundtrack.",
    "The pros call this 'the easy half'. Ignore them. They say that about everything.",
    "Midway point! Hold your breath if it helps, just remember to exhale eventually.",
    "You have come too far to stop now. Pros would say 'no pressure'. Pros are goofy.",
    "Half done. The finish line is rooting for you.",
};

// ----------------------------------------------------------------------------
//  PLATFORMER: FIRST CHECKPOINT OF THE ATTEMPT
//  (Platformer levels have no percentage, so this is shown the first time you
//   activate a checkpoint after starting from the very beginning.)
// ----------------------------------------------------------------------------
inline const std::vector<std::string> PLATFORMER_CHECKPOINT = {
    "First checkpoint! The pros would call that 'a Tuesday'.",
    "Checkpoint secured. That counts as progress, even if it took 40 tries.",
    "Take a breath. Platformers reward patience, not panic.",
    "Somewhere a top player is already speedrunning this. Let them. You do you.",
    "A checkpoint is just the game saying 'good job, now suffer more'.",
    "Safe for now! Pros stroll through here like it's a hallway. Enjoy the stroll.",
    "One checkpoint at a time. That's how every mountain gets climbed.",
    "Nice grab! Somewhere a platformer demon beater just nodded slightly.",
    "Progress saved. Dignity still pending.",
    "You made it to a checkpoint. A pro would say 'meh'. We say 'nice!'",
};

} // namespace quotes
