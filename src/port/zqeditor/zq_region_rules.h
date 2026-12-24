// The rules that get in the way of 3.0's scrolling regions, as upstream's map settings list them (part of
// zq_rules_editor.cpp): the compatibility rules of February 2025, whose old behavior regions aren't tried
// with, and "Subscreen Appears Above Sprites", without which the taller view's sprites cover the subscreen.
//
// Written for the port (the list from upstream ZQuest Classic's zq/dialog/edit_region.cpp, GPL).

// better off
const short kRegionRulesOff[] =
{
    59, 133, 136, 137, 138, 140, 145, 147, 148, 149, 151, 154, 155, 158, 159, 160, 170, 175, 176, 177, 184, 185, 186,
    192, 193, 208, 211, 212, 213, 230, 231, 236, 239, 241, 242, 243, 248, 249, 250, 253, 256, 262, 263, 266, 269, 271,
    272, 274, 275, 276, 277, 278, 279, 280, 281, 283, 284, 285, 286, 287, 288, 289, 290, 291, 295, 302, 313, 314, 315,
    316, 317, 318, 319, 320, 322, 323, 325, 326, 327, 328, 333, 334, 336, 337, 338, 341, 343, 344, 345, 347, 348, 351,
    352, 353, 354, 355, 356, 357, 400, 401, 402, 403, 405, 410, 411, 412, 413, 414, 415, 418, 420, 426, 427, 428, 429,
    433, 436, 437, 438, 442, 443, 444, 445, 481, 560, 561, 563, 648, 680, 692
};

// better on
const short kRegionRulesOn[] = { 123 };
