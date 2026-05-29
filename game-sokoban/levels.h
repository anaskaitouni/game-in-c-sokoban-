#ifndef LEVELS_H
#define LEVELS_H

// Solvable Sokoban levels
// Legend: # = wall, @ = player, $ = box, . = target, space = floor
// Each level has equal number of boxes and targets

const char *level_easy[] = {
    "  #####  ",
    "  #   #  ",
    "  #$  #  ",
    "###  $## ",
    "#  $  . #",
    "#  . .@# ",
    "####   # ",
    "   ##### "
}; // 3 boxes, 3 targets - solvable

const char *level_medium[] = {
    "  ######  ",
    "  #    #  ",
    "  # $  #  ",
    "### $  #  ",
    "#  $ $ #  ",
    "#  . . ###",
    "### . .  #",
    "  #      #",
    "  #   @#  ",
    "  ####### "
}; // 4 boxes, 4 targets - solvable

const char *level_hard[] = {
    "    #####     ",
    "    #   #     ",
    "    #   #     ",
    "  ### $ ###   ",
    "  #  $ $  #   ",
    "  # $     #   ",
    "### # ## # ###",
    "#   # ## #   #",
    "# $  $       #",
    "#  . . .    # ",
    "### . . .  ###",
    "  #    @    # ",
    "  ########### "
}; // 6 boxes, 6 targets - solvable (harder puzzle with more obstacles)

#endif // LEVELS_H

