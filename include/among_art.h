#pragma once

#include <Arduino.h>
#include <stdint.h>

namespace AmongArt {

constexpr uint8_t NUM_COLORS       = 18;
constexpr uint8_t NUM_POSTURES     = 20;
constexpr uint8_t NUM_HATS         = 12;
constexpr uint8_t NUM_BGS          = 6;
constexpr uint8_t NUM_PICTURES     = 100;
constexpr uint8_t POSTURE_IMPOSTOR = 11;
constexpr uint8_t IMPOSTOR_DENOM   = 10;  // 1 in 10 (10%) chance to reveal an Impostor

struct Rgb {
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

struct ColorTheme {
  const char* name;
  Rgb mainRgb;       // Suit main (LCD)
  Rgb shadowRgb;     // Suit shadow / backpack (LCD)
  Rgb hiRgb;         // Suit top highlight (LCD)
  Rgb ledMain;       // Tuned vivid color for 5x5 SK6812 LEDs
  Rgb ledShadow;     // Dimmed/shaded color for backpack on 5x5 LEDs
};

// 18 classic Among Us colors
static const ColorTheme COLORS[NUM_COLORS] = {
  {"Red",     {197,  17,  17}, {122,   8,  56}, {245,  88,  88}, {255,  15,  15}, {120,   5,  20}},
  {"Blue",    { 19,  46, 209}, {  9,  21, 142}, { 90, 125, 255}, { 20,  60, 255}, {  8,  20, 120}},
  {"Green",   { 17, 127,  45}, { 10,  77,  46}, { 72, 195, 100}, { 15, 190,  45}, {  6,  80,  22}},
  {"Pink",    {237,  84, 186}, {171,  43, 173}, {255, 155, 222}, {255,  45, 180}, {130,  15,  95}},
  {"Orange",  {239, 125,  13}, {179,  62,  21}, {255, 182,  82}, {255, 100,   5}, {135,  42,   4}},
  {"Yellow",  {245, 245,  87}, {194, 135,  34}, {255, 255, 175}, {255, 220,  15}, {130,  95,   8}},
  {"Black",   { 63,  71,  78}, { 30,  31,  38}, {112, 124, 136}, { 75,  85, 105}, { 32,  36,  48}},
  {"White",   {214, 224, 240}, {131, 148, 191}, {255, 255, 255}, {235, 240, 255}, {100, 115, 145}},
  {"Purple",  {107,  47, 187}, { 59,  23, 124}, {168, 110, 240}, {145,  30, 255}, { 65,  12, 125}},
  {"Brown",   {113,  73,  30}, { 94,  38,  21}, {168, 118,  66}, {165,  82,  24}, { 80,  34,  10}},
  {"Cyan",    { 56, 254, 220}, { 36, 168, 190}, {168, 255, 244}, { 15, 255, 210}, {  8, 110, 105}},
  {"Lime",    { 80, 239,  57}, { 21, 167,  66}, {162, 255, 138}, { 85, 255,  20}, { 25, 120,  15}},
  {"Maroon",  {120,  32,  54}, { 68,  18,  34}, {182,  76,  98}, {175,  20,  55}, { 82,   8,  24}},
  {"Rose",    {236, 192, 211}, {180, 123, 153}, {255, 230, 242}, {255, 135, 185}, {125,  60,  90}},
  {"Banana",  {255, 253, 180}, {209, 193, 112}, {255, 255, 225}, {255, 245, 110}, {125, 115,  45}},
  {"Gray",    {112, 132, 150}, { 70,  86, 102}, {166, 186, 204}, {130, 150, 175}, { 58,  68,  82}},
  {"Tan",     {146, 135, 118}, { 97,  86,  72}, {198, 186, 168}, {190, 165, 120}, { 90,  75,  52}},
  {"Coral",   {236, 117, 120}, {179,  67,  78}, {255, 170, 172}, {255,  78,  85}, {130,  32,  42}},
};

struct HatDef {
  const char* name;
  Rgb primary;
  Rgb secondary;
  // 4 rows x 8 cols centered above head (placed at headX - 4, headY - 3)
  // Legend: '.' transparent, '#' outline, '1' primary, '2' secondary
  const char* rows[4];
};

static const HatDef HATS[NUM_HATS] = {
  {"None", {0, 0, 0}, {0, 0, 0}, {
    "........",
    "........",
    "........",
    "........"
  }},
  {"Crown", {255, 208, 32}, {220, 40, 60}, {
    "........",
    ".#.#.#..",
    ".#121#..",
    ".#####.."
  }},
  {"Leaf", {64, 214, 72}, {30, 140, 48}, {
    "...##...",
    "..#11#..",
    "...#2#..",
    "....#..."
  }},
  {"Halo", {255, 242, 110}, {255, 255, 210}, {
    "..####..",
    ".#2112#.",
    "..####..",
    "........"
  }},
  {"Horns", {220, 35, 45}, {120, 15, 25}, {
    "........",
    ".#....#.",
    ".#1..1#.",
    "..#22#.."
  }},
  {"TopHat", {45, 48, 60}, {210, 42, 52}, {
    "..####..",
    "..#11#..",
    "..#22#..",
    ".######."
  }},
  {"Party", {255, 70, 190}, {60, 230, 255}, {
    "...#2#..",
    "..#11#..",
    "..#21#..",
    ".######."
  }},
  {"Chef", {245, 248, 255}, {190, 200, 215}, {
    ".######.",
    "#111111#",
    ".#2112#.",
    "..####.."
  }},
  {"Flower", {255, 95, 165}, {255, 225, 60}, {
    "..#11#..",
    ".#1221#.",
    "..#11#..",
    "...##..."
  }},
  {"Beanie", {235, 85, 45}, {255, 215, 120}, {
    "...##...",
    "..#22#..",
    ".#1111#.",
    ".######."
  }},
  {"Antenna", {90, 245, 255}, {165, 180, 195}, {
    "...#1#..",
    "...#1#..",
    "....#2..",
    "...###.."
  }},
  {"Egg", {255, 252, 240}, {255, 190, 20}, {
    "........",
    "..####..",
    ".#1221#.",
    ".######."
  }}
};

// Pixel codes for 16x16 LCD sprites and 5x5 LED sprites:
//   '.' = transparent / background
//   '#' = outline (dark)
//   'B' = suit main
//   'S' = suit shadow / backpack
//   'H' = suit highlight
//   'V' = visor main
//   'W' = visor specular highlight (white)
//   'D' = visor lower shade
//   'A' = posture accent 1
//   'C' = posture accent 2
//   'O' = crisp white / bone / prop highlight
struct PostureDef {
  const char* name;
  Rgb accent1;
  Rgb accent2;
  bool allowHat;
  int8_t hatOffsetX;   // Offset from default (4, 0) in 16x16 sprite coords
  int8_t hatOffsetY;
  const char* sprite16[16];
  const char* sprite5[5];
};

// 20 distinct Among Us postures!
static const PostureDef POSTURES[NUM_POSTURES] = {
  // 0: Standing Right (classic)
  {
    "Standing",
    {255, 220, 60}, {180, 200, 220}, true, 4, 0,
    {
      "................",
      "................",
      "................",
      ".....######.....",
      "....#HHBBBB#....",
      "...#BBBB#####...",
      "..##BBB#WWVVV#..",
      ".#S#BBB#VVVVV#..",
      ".#S#BBB#DDDDD#..",
      ".#S#BBBB#####...",
      ".#S#BBBBBBBB#...",
      "..##SSBBBBBB#...",
      "...#SSSBBBBB#...",
      "...#SS#..#BB#...",
      "...#SS#..#BB#...",
      "....##....##...."
    },
    {
      ".BBB.",
      "SBBVV",
      "SBBBB",
      ".BBBB",
      ".B.B."
    }
  },
  // 1: Standing Left (mirrored)
  {
    "Look Left",
    {255, 220, 60}, {180, 200, 220}, true, 4, 0,
    {
      "................",
      "................",
      "................",
      ".....######.....",
      "....#BBBBHH#....",
      "...#####BBBB#...",
      "..#VVVWW#BBB##..",
      "..#VVVVV#BBB#S#.",
      "..#DDDDD#BBB#S#.",
      "...#####BBBB#S#.",
      "...#BBBBBBBB#S#.",
      "...#BBBBBBSS##..",
      "...#BBBBBSSS#...",
      "...#BB#..#SS#...",
      "...#BB#..#SS#...",
      "....##....##...."
    },
    {
      ".BBB.",
      "VVBBS",
      "BBBBS",
      "BBBB.",
      ".B.B."
    }
  },
  // 2: Walking Right
  {
    "Walking R",
    {180, 210, 255}, {255, 255, 255}, true, 5, 0,
    {
      "................",
      "................",
      "................",
      "......######....",
      ".....#HHBBBB#...",
      "....#BBB#####...",
      "...##BB#WWVVV#..",
      "..#S#BB#VVVVV#..",
      "..#S#BB#DDDDD#..",
      "..#S#BBB#####...",
      "..#S#BBBBBBB#...",
      "...##SSBBBBB#...",
      "....#SS#.#BB#...",
      "...#SS#...#BB#..",
      "..#SS#.....#BB#.",
      "...##.......##.."
    },
    {
      "..BBB",
      "SBBVV",
      "SBBBB",
      ".B.BB",
      "B...B"
    }
  },
  // 3: Walking Left
  {
    "Walking L",
    {180, 210, 255}, {255, 255, 255}, true, 3, 0,
    {
      "................",
      "................",
      "................",
      "....######......",
      "...#BBBBHH#.....",
      "...#####BBB#....",
      "..#VVVWW#BB##...",
      "..#VVVVV#BB#S#..",
      "..#DDDDD#BB#S#..",
      "...#####BBB#S#..",
      "...#BBBBBBB#S#..",
      "...#BBBBBSS##...",
      "...#BB#.#SS#....",
      "..#BB#...#SS#...",
      ".#BB#.....#SS#..",
      "..##.......##..."
    },
    {
      "BBB..",
      "VVBBS",
      "BBBBS",
      "BB.B.",
      "B...B"
    }
  },
  // 4: Running Fast (with speed lines!)
  {
    "Sprinting",
    {90, 225, 255}, {255, 255, 255}, true, 6, 0,
    {
      "................",
      "................",
      "................",
      ".......######...",
      "......#HHBBBB#..",
      ".CC..#BBB#####..",
      "....##BB#WWVVV#.",
      "AA.#S#BB#VVVVV#.",
      "...#S#BB#DDDDD#.",
      ".CC#S#BBB#####..",
      "....#BBBBBBBB#..",
      "AA..#SSBBBBB#...",
      "...#SS#..#BB#...",
      "..#SS#....#BB#..",
      ".##S#......##B#.",
      "..##........##.."
    },
    {
      "C.BBB",
      "A.BVV",
      "CSBBB",
      ".B..B",
      "B...B"
    }
  },
  // 5: Jumping / Zero-G Hop
  {
    "Jumping",
    {255, 230, 80}, {110, 240, 255}, true, 4, -1,
    {
      "................",
      "................",
      ".....######.....",
      "....#HHBBBB#....",
      "...#BBBB#####...",
      "..##BBB#WWVVV#..",
      ".#S#BBB#VVVVV#..",
      ".#S#BBB#DDDDD#..",
      ".#S#BBBB#####...",
      "..##SSBBBBBB#...",
      "...#SS#..#BB#...",
      "..#SS#....#BB#..",
      "...##......##...",
      "..A....CC....A..",
      "....C......C....",
      "................"
    },
    {
      ".BBB.",
      "SBBVV",
      "SBBBB",
      "B...B",
      ".A.A."
    }
  },
  // 6: Crouching / Sneaking
  {
    "Sneaking",
    {150, 170, 200}, {255, 210, 80}, true, 4, 3,
    {
      "................",
      "................",
      "................",
      "................",
      "................",
      "................",
      "....########....",
      "...#HHBBBBBB#...",
      "..#BBBB######...",
      ".##BBB#WWVVVV#..",
      "#S#BBB#DDDDDD#..",
      "#S#BBBB######...",
      ".##SSBBBBBBB#...",
      "..#SSS#..#BB#...",
      "..#####..####...",
      "................"
    },
    {
      ".....",
      ".....",
      ".BBB.",
      "SBBVV",
      "SB.B."
    }
  },
  // 7: Sitting / Chilling
  {
    "Sitting",
    {120, 220, 255}, {255, 255, 255}, true, 3, 1,
    {
      "................",
      "................",
      "................",
      "................",
      "....######......",
      "...#HHBBBB#.....",
      "..#BBBB#####....",
      ".##BBB#WWVVV#...",
      "#S#BBB#VVVVV#...",
      "#S#BBB#DDDDD#...",
      "#S#BBBB#####....",
      ".##SSBBBBBB##...",
      "..#SSBBBBBBBB#..",
      "..#SSSSS#BBBB#..",
      "...######.##.#..",
      "................"
    },
    {
      ".....",
      ".BBB.",
      "SBBVV",
      "SBBBB",
      ".BBBB"
    }
  },
  // 8: Dead Body (Classic Half + Bone!)
  {
    "Dead Body",
    {215, 25, 35}, {140, 15, 25}, false, 0, 0,
    {
      "................",
      "................",
      "......####......",
      ".....#OOOO#.....",
      ".....#O##O#.....",
      "......#OO#......",
      "......#OO#......",
      "....###OO###....",
      "...#AAAOOAAA#...",
      "..##BBBBBBBB#...",
      ".#S#BBBBBBBB#...",
      ".#S#SSBBBBBB#...",
      "..##SSBBBBBB#...",
      "...#SS#..#BB#...",
      "...#SS#..#BB#...",
      "....##....##...."
    },
    {
      "..O..",
      ".OOO.",
      "SBBB.",
      "SBBB.",
      ".B.B."
    }
  },
  // 9: Ghost (Floating with Wavy Tail)
  {
    "Ghost",
    {180, 240, 255}, {255, 255, 220}, true, 4, 0,
    {
      "................",
      "................",
      "................",
      ".....######.....",
      "....#HHBBBB#....",
      "...#BBBB#####...",
      "..##BBB#WWVVV#..",
      ".#S#BBB#VVVVV#..",
      ".#S#BBB#DDDDD#..",
      ".#S#BBBB#####...",
      "..##BBBBBBBB#...",
      "...#BBBSSBBB#...",
      "....#BB##BB#....",
      ".....#B#.#B#....",
      "......#...#.....",
      "................"
    },
    {
      ".BBB.",
      "SBBVV",
      "SBBBB",
      ".B.B.",
      "..B.."
    }
  },
  // 10: Venting (Popping Out of Floor Vent!)
  {
    "Venting!",
    {62, 72, 86}, {152, 168, 186}, true, 4, 0,
    {
      "................",
      "................",
      "................",
      ".....######.....",
      "....#HHBBBB#....",
      "...#BBBB#####...",
      "..##BBB#WWVVV#..",
      ".#S#BBB#VVVVV#..",
      ".#S#BBB#DDDDD#..",
      ".#S#BBBB#####...",
      "################",
      "#CCCCCCCCCCCCCC#",
      "#CAAAAAAAAAAAA##",
      "#CACCACCACCACCC#",
      "#CAAAAAAAAAAAA##",
      "################"
    },
    {
      ".BBB.",
      "SBBVV",
      "CCCCC",
      "ACACA",
      "AAAAA"
    }
  },
  // 11: Impostor Tongue Attack!
  {
    "Impostor",
    {235, 28, 48}, {255, 130, 145}, true, 2, 0,
    {
      "................",
      "................",
      "................",
      "...######.......",
      "..#HHBBBB#......",
      ".#BBBB#####.....",
      "##BBB#WWVVV#....",
      "#S#BB#VVVVV#....",
      "#S#BB#DDDDD#....",
      "#S#BBB#####..##.",
      "#S#BB#AAAA###CA#",
      "##SS#AAAAAAAAA#.",
      ".#SSS########...",
      ".#SS#..#BB#.....",
      ".#SS#..#BB#.....",
      "..##....##......"
    },
    {
      ".BB..",
      "SBVV.",
      "SBBAA",
      ".BBB.",
      ".B.B."
    }
  },
  // 12: Reporting / Alarm!
  {
    "Report!",
    {255, 50, 40}, {255, 225, 50}, true, 2, 0,
    {
      "................",
      "............##..",
      "...........#AC#.",
      "...######..#AC#.",
      "..#HHBBBB#.#AC#.",
      ".#BBBB#####.#A#.",
      "##BBB#WWVVV#....",
      "#S#BB#VVVVV#.#C#",
      "#S#BB#DDDDD#.##.",
      "#S#BBB#####.....",
      "#S#BBBBBBBB#....",
      "##SSBBBBBBB#....",
      ".#SSSBBBBBB#....",
      ".#SS#..#BB#.....",
      ".#SS#..#BB#.....",
      "..##....##......"
    },
    {
      ".BB.A",
      "SBVVA",
      "SBB.C",
      ".BBB.",
      ".B.B."
    }
  },
  // 13: Ejected / Floating Sideways in Space
  {
    "Ejected",
    {255, 240, 140}, {130, 200, 255}, false, 0, 0,
    {
      "................",
      "................",
      "..A.........C...",
      ".....####.......",
      "....#HHBB##.....",
      "...#BBBB#VV#....",
      "..#S#BBB#WWV#...",
      "..#S#BBB#DDD#...",
      "...#S#BBB###....",
      "....#BBBBBB#....",
      ".....#SS#BB#....",
      "....#SS#.#BB#...",
      ".....##...##....",
      ".C...........A..",
      "................",
      "................"
    },
    {
      "..BB.",
      ".BVV.",
      "SBBB.",
      "B..B.",
      "....A"
    }
  },
  // 14: Upside Down (Zero-G Flip!)
  {
    "Zero-G",
    {130, 220, 255}, {255, 240, 120}, false, 0, 0,
    {
      "....##....##....",
      "...#SS#..#BB#...",
      "...#SS#..#BB#...",
      "...#SSSBBBBB#...",
      "..##SSBBBBBB#...",
      ".#S#BBBBBBBB#...",
      ".#S#BBBB#####...",
      ".#S#BBB#DDDDD#..",
      ".#S#BBB#VVVVV#..",
      "..##BBB#WWVVV#..",
      "...#BBBB#####...",
      "....#HHBBBB#....",
      ".....######.....",
      "..A..........C..",
      ".......C........",
      "................"
    },
    {
      ".B.B.",
      ".BBBB",
      "SBBBB",
      "SBBVV",
      ".BBB."
    }
  },
  // 15: Dancing / Celebrating!
  {
    "Dancing",
    {255, 220, 40}, {255, 90, 200}, true, 4, 0,
    {
      "..A..........C..",
      "................",
      "................",
      ".....######.....",
      "....#HHBBBB#....",
      "...#BBBB#####...",
      "..##BBB#WWVVV#..",
      ".#S#BBB#VVVVV#..",
      ".#S#BBB#DDDDD#..",
      "#BB#BBBB#####BB#",
      ".##.BBBBBBBB.##.",
      "...#SSBBBBBB#...",
      "..#SS#....#BB#..",
      ".#SS#......#BB#.",
      "..##........##..",
      "................"
    },
    {
      "A.B.C",
      "SBBVV",
      "SBBBB",
      ".BBB.",
      "B...B"
    }
  },
  // 16: Waving Hello!
  {
    "Waving",
    {255, 230, 90}, {255, 255, 255}, true, 3, 0,
    {
      "................",
      "................",
      "............C...",
      "....######...#..",
      "...#HHBBBB#.#B#.",
      "..#BBBB#####BB#.",
      ".##BBB#WWVVV##..",
      "#S#BBB#VVVVV#...",
      "#S#BBB#DDDDD#...",
      "#S#BBBB#####....",
      "#S#BBBBBBBB#....",
      ".##SSBBBBBB#....",
      "..#SSSBBBBB#....",
      "..#SS#..#BB#....",
      "..#SS#..#BB#....",
      "...##....##....."
    },
    {
      ".BB.B",
      "SBVVB",
      "SBBB.",
      ".BBB.",
      ".B.B."
    }
  },
  // 17: Sleeping / Zzz
  {
    "Sleeping",
    {130, 195, 255}, {255, 240, 140}, false, 0, 0,
    {
      "................",
      ".........CCC....",
      "..........C.....",
      ".........CCC....",
      ".....AA.........",
      "......A.........",
      ".....AA.........",
      "................",
      "...#######......",
      "..#SSSSSSS###...",
      ".#BBBBBBBB#WW#..",
      ".#BBBBBBBB#VV#..",
      ".#BB####BB#DD#..",
      ".#BB#..#BBBB#...",
      "..##....####....",
      "................"
    },
    {
      "...CC",
      "..A..",
      "SSBB.",
      "BBBVV",
      "B.BB."
    }
  },
  // 18: Medbay Scan!
  {
    "MedScan",
    {40, 255, 130}, {160, 255, 200}, true, 4, 0,
    {
      "................",
      "................",
      "................",
      ".C...######...C.",
      "....#HHBBBB#....",
      "A..#BBBB#####..A",
      "..##BBB#WWVVV#..",
      "A#S#BBB#VVVVV#.A",
      ".#S#BBB#DDDDD#..",
      "A#S#BBBB#####..A",
      ".#S#BBBBBBBB#...",
      "A.##SSBBBBBB#..A",
      "...#SSSBBBBB#...",
      "A..#SS#..#BB#..A",
      ".CC#SS#..#BB#CC.",
      ".AAAAAAAAAAAAAA."
    },
    {
      "ABBBA",
      ".BBVV",
      "ABBBA",
      ".BBB.",
      "AB.BA"
    }
  },
  // 19: Emergency Meeting Button!
  {
    "Meeting!",
    {240, 35, 35}, {160, 175, 195}, true, 1, 0,
    {
      "................",
      "................",
      "................",
      "..######........",
      ".#HHBBBB#.......",
      "#BBBB#####......",
      "#S#BB#WWVV#.....",
      "#S#BB#VVVV#.....",
      "#S#BB#DDDD#..##.",
      "#S#BBB####..#AA#",
      ".##BBBBBB##.#AA#",
      "..#SSBBBB#.#CCCC",
      "..#SSBBBB#.#CCCC",
      "..#SS#.#B#.#CCCC",
      "..#SS#.#B#.#CCCC",
      "...##...#..#####"
    },
    {
      ".BB..",
      "SBVV.",
      "SBB.A",
      ".BBCC",
      ".B.CC"
    }
  }
};

// Background themes for M5AtomS3R 128x128 LCD
struct BgTheme {
  const char* name;
  Rgb topColor;
  Rgb bottomColor;
  Rgb starColor;
  Rgb accentColor;
};

static const BgTheme BG_THEMES[NUM_BGS] = {
  {"Deep Space", {  8,  10,  26}, { 18,  22,  52}, {235, 240, 255}, { 90, 130, 255}},
  {"Nebula",     { 28,  10,  42}, { 12,  26,  56}, {255, 210, 245}, {190,  80, 255}},
  {"Skeld Deck", { 22,  28,  38}, { 36,  44,  58}, {150, 180, 210}, { 70, 190, 220}},
  {"Reactor",    { 36,  10,  16}, { 18,  12,  28}, {255, 180, 160}, {240,  60,  70}},
  {"Medbay",     {  8,  30,  26}, { 12,  20,  36}, {180, 255, 225}, { 40, 235, 145}},
  {"Polus Snow", { 16,  24,  44}, { 34,  48,  74}, {240, 250, 255}, {140, 215, 255}},
};

// Visor tint variants
enum VisorStyle : uint8_t {
  VISOR_CLASSIC = 0, // Classic glossy cyan
  VISOR_GOLD    = 1, // Astronaut gold visor
  VISOR_RED     = 2, // Sus crimson visor
  VISOR_MINT    = 3, // Neon mint visor
};

struct AmongPicture {
  uint8_t colorIdx;   // 0..17
  uint8_t postureIdx; // 0..19
  uint8_t hatIdx;     // 0..11
  uint8_t bgIdx;      // 0..5
  uint8_t visorStyle; // 0..3
};

// 100 unique curated Among Us pictures spanning all 18 colors, all 20 postures,
// all 12 hats, 6 space/ship backdrops, and 4 visor tints!
// Every posture appears 5 times in distinct colors & hats; every color appears 5-6 times.
static const AmongPicture PICTURES[NUM_PICTURES] = {
  // 00..19: First pass through all 20 postures (classic visors + iconic colors)
  { 0,  0,  1, 0, 0}, // 00: Red Standing + Crown
  { 1,  1,  2, 2, 0}, // 01: Blue Look Left + Leaf
  { 2,  2,  0, 0, 0}, // 02: Green Walking R
  { 3,  3,  8, 1, 0}, // 03: Pink Walking L + Flower
  { 4,  4,  9, 3, 0}, // 04: Orange Sprinting + Beanie
  { 5,  5,  6, 0, 0}, // 05: Yellow Jumping + Party
  { 6,  6,  5, 2, 1}, // 06: Black Sneaking + TopHat (Gold visor)
  { 7,  7,  7, 5, 0}, // 07: White Sitting + Chef
  { 8,  8,  0, 3, 0}, // 08: Purple Dead Body
  { 9,  9,  3, 1, 0}, // 09: Brown Ghost + Halo
  {10, 10, 10, 2, 0}, // 10: Cyan Venting! + Antenna
  {11, 11,  4, 3, 2}, // 11: Lime Impostor + Horns (Red visor)
  {12, 12,  0, 3, 0}, // 12: Maroon Report!
  {13, 13,  0, 0, 0}, // 13: Rose Ejected
  {14, 14,  0, 1, 0}, // 14: Banana Zero-G
  {15, 15,  6, 2, 0}, // 15: Gray Dancing + Party
  {16, 16, 11, 5, 0}, // 16: Tan Waving + Egg
  {17, 17,  0, 0, 0}, // 17: Coral Sleeping
  {10, 18,  0, 4, 3}, // 18: Cyan MedScan (Mint visor)
  { 0, 19,  4, 3, 2}, // 19: Red Meeting! + Horns (Red visor)

  // 20..39: Second pass through all 20 postures
  {11,  0,  2, 4, 0}, // 20: Lime Standing + Leaf
  { 3,  1,  1, 1, 1}, // 21: Pink Look Left + Crown (Gold)
  { 4,  2, 11, 2, 0}, // 22: Orange Walking R + Egg
  { 5,  3,  6, 0, 0}, // 23: Yellow Walking L + Party
  { 0,  4,  4, 3, 2}, // 24: Red Sprinting + Horns
  {10,  5,  3, 5, 0}, // 25: Cyan Jumping + Halo
  { 8,  6,  9, 1, 0}, // 26: Purple Sneaking + Beanie
  { 2,  7,  2, 4, 0}, // 27: Green Sitting + Leaf
  { 1,  8,  0, 2, 0}, // 28: Blue Dead Body
  { 7,  9,  3, 0, 0}, // 29: White Ghost + Halo
  { 6, 10,  5, 2, 2}, // 30: Black Venting! + TopHat
  { 0, 11,  0, 3, 2}, // 31: Red Impostor
  { 5, 12,  7, 2, 0}, // 32: Yellow Report! + Chef
  { 4, 13,  0, 0, 1}, // 33: Orange Ejected (Gold)
  { 3, 14,  0, 1, 0}, // 34: Pink Zero-G
  {14, 15,  1, 0, 0}, // 35: Banana Dancing + Crown
  {13, 16,  8, 1, 0}, // 36: Rose Waving + Flower
  { 9, 17,  0, 5, 0}, // 37: Brown Sleeping
  { 7, 18, 10, 4, 3}, // 38: White MedScan + Antenna
  { 1, 19,  5, 2, 0}, // 39: Blue Meeting! + TopHat

  // 40..59: Third pass through all 20 postures
  { 6,  0,  5, 0, 1}, // 40: Black Standing + TopHat (Gold)
  {10,  1, 10, 5, 3}, // 41: Cyan Look Left + Antenna
  {12,  2,  4, 3, 0}, // 42: Maroon Walking R + Horns
  {13,  3,  8, 1, 0}, // 43: Rose Walking L + Flower
  {14,  4,  6, 0, 0}, // 44: Banana Sprinting + Party
  {15,  5, 10, 2, 0}, // 45: Gray Jumping + Antenna
  {16,  6, 11, 5, 0}, // 46: Tan Sneaking + Egg
  {17,  7,  8, 1, 0}, // 47: Coral Sitting + Flower
  { 0,  8,  0, 3, 0}, // 48: Red Dead Body
  {10,  9,  0, 0, 3}, // 49: Cyan Ghost
  { 8, 10,  4, 1, 2}, // 50: Purple Venting! + Horns
  { 6, 11,  5, 3, 2}, // 51: Black Impostor + TopHat
  { 2, 12,  2, 4, 0}, // 52: Green Report! + Leaf
  {11, 13,  0, 0, 3}, // 53: Lime Ejected
  { 1, 14,  0, 5, 0}, // 54: Blue Zero-G
  { 3, 15,  8, 1, 0}, // 55: Pink Dancing + Flower
  { 5, 16,  1, 0, 1}, // 56: Yellow Waving + Crown
  { 7, 17,  0, 5, 0}, // 57: White Sleeping
  { 2, 18,  2, 4, 3}, // 58: Green MedScan + Leaf
  { 4, 19,  9, 3, 0}, // 59: Orange Meeting! + Beanie

  // 60..79: Fourth pass through all 20 postures
  { 8,  0,  1, 1, 1}, // 60: Purple Standing + Crown
  { 7,  1,  7, 5, 0}, // 61: White Look Left + Chef
  { 1,  2,  9, 2, 0}, // 62: Blue Walking R + Beanie
  { 9,  3, 11, 2, 0}, // 63: Brown Walking L + Egg
  {11,  4, 10, 4, 3}, // 64: Lime Sprinting + Antenna
  {17,  5,  8, 1, 0}, // 65: Coral Jumping + Flower
  {12,  6,  4, 3, 2}, // 66: Maroon Sneaking + Horns
  {14,  7,  6, 0, 0}, // 67: Banana Sitting + Party
  { 5,  8,  0, 2, 0}, // 68: Yellow Dead Body
  { 3,  9,  3, 1, 0}, // 69: Pink Ghost + Halo
  { 0, 10,  9, 3, 2}, // 70: Red Venting! + Beanie
  {12, 11,  4, 3, 2}, // 71: Maroon Impostor + Horns
  {15, 12, 10, 2, 0}, // 72: Gray Report! + Antenna
  { 6, 13,  0, 0, 1}, // 73: Black Ejected (Gold)
  {16, 14,  0, 5, 0}, // 74: Tan Zero-G
  { 4, 15,  6, 0, 0}, // 75: Orange Dancing + Party
  {11, 16,  2, 4, 0}, // 76: Lime Waving + Leaf
  {13, 17,  0, 1, 0}, // 77: Rose Sleeping
  {17, 18,  7, 4, 3}, // 78: Coral MedScan + Chef
  { 8, 19,  1, 1, 1}, // 79: Purple Meeting! + Crown

  // 80..99: Fifth pass through all 20 postures (rare skins & fun combos)
  {13,  0,  8, 1, 0}, // 80: Rose Standing + Flower
  {15,  1,  5, 2, 1}, // 81: Gray Look Left + TopHat
  {17,  2,  6, 0, 0}, // 82: Coral Walking R + Party
  {16,  3,  7, 5, 0}, // 83: Tan Walking L + Chef
  { 1,  4,  1, 0, 1}, // 84: Blue Sprinting + Crown
  { 2,  5,  2, 4, 0}, // 85: Green Jumping + Leaf
  { 9,  6,  5, 2, 0}, // 86: Brown Sneaking + TopHat
  {15,  7, 10, 2, 0}, // 87: Gray Sitting + Antenna
  {16,  8,  0, 5, 0}, // 88: Tan Dead Body
  {14,  9,  3, 0, 1}, // 89: Banana Ghost + Halo
  { 4, 10, 11, 3, 0}, // 90: Orange Venting! + Egg
  { 8, 11,  1, 1, 2}, // 91: Purple Impostor + Crown (Red visor)
  { 9, 12,  9, 2, 0}, // 92: Brown Report! + Beanie
  { 7, 13,  0, 5, 0}, // 93: White Ejected
  {12, 14,  0, 3, 2}, // 94: Maroon Zero-G (Red visor)
  {10, 15,  3, 0, 3}, // 95: Cyan Dancing + Halo (Mint visor)
  { 6, 16,  5, 2, 1}, // 96: Black Waving + TopHat (Gold)
  { 2, 17,  0, 4, 0}, // 97: Green Sleeping
  { 5, 18,  3, 4, 3}, // 98: Yellow MedScan + Halo
  { 3, 19,  6, 1, 0}, // 99: Pink Meeting! + Party
};

inline Rgb visorMainColor(uint8_t style) {
  switch (style) {
    case VISOR_GOLD: return {255, 215,  80};
    case VISOR_RED:  return {255,  85,  95};
    case VISOR_MINT: return {115, 255, 215};
    default:         return {142, 232, 255};
  }
}

inline Rgb visorDarkColor(uint8_t style) {
  switch (style) {
    case VISOR_GOLD: return {185, 128,  20};
    case VISOR_RED:  return {165,  24,  38};
    case VISOR_MINT: return { 42, 165, 135};
    default:         return { 66, 144, 176};
  }
}

inline Rgb visorLedColor(uint8_t style) {
  switch (style) {
    case VISOR_GOLD: return {255, 200,  40};
    case VISOR_RED:  return {255,  40,  55};
    case VISOR_MINT: return { 70, 255, 195};
    default:         return {130, 235, 255};
  }
}

// Fisher-Yates shuffled deck so button presses always jump randomly
// through all 100 pictures without immediate repeats.
class PictureRandomizer {
 public:
  void begin(uint32_t seed) {
    state_ = seed ? seed : 0xA3060521u;
    for (uint8_t i = 0; i < NUM_PICTURES; ++i) {
      deck_[i] = i;
    }
    shuffle(-1);
    cursor_ = 0;
  }

  uint8_t next() {
    if (cursor_ >= NUM_PICTURES) {
      shuffle(last_);
      cursor_ = 0;
    }
    last_ = deck_[cursor_++];
    return last_;
  }

  // Exact 1-in-IMPOSTOR_DENOM (1/10) chance roll
  bool rollImpostor() {
    return (nextRand() % IMPOSTOR_DENOM) == 0;
  }

  // Draw next non-impostor crewmate picture from the shuffled deck
  uint8_t nextCrewmate() {
    for (uint8_t tries = 0; tries < NUM_PICTURES; ++tries) {
      uint8_t idx = next();
      if (PICTURES[idx].postureIdx != POSTURE_IMPOSTOR) {
        return idx;
      }
    }
    return next();
  }

  uint8_t current() const { return last_ >= 0 ? static_cast<uint8_t>(last_) : 0; }

 private:
  uint32_t nextRand() {
    // xorshift32
    uint32_t x = state_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state_ = x;
    return x;
  }

  void shuffle(int16_t avoidFirst) {
    for (int i = NUM_PICTURES - 1; i > 0; --i) {
      uint8_t j = nextRand() % static_cast<uint32_t>(i + 1);
      uint8_t tmp = deck_[i];
      deck_[i] = deck_[j];
      deck_[j] = tmp;
    }
    if (avoidFirst >= 0 && deck_[0] == static_cast<uint8_t>(avoidFirst)) {
      uint8_t swapIdx = 1 + (nextRand() % (NUM_PICTURES - 1));
      uint8_t tmp = deck_[0];
      deck_[0] = deck_[swapIdx];
      deck_[swapIdx] = tmp;
    }
  }

  uint8_t deck_[NUM_PICTURES];
  uint8_t cursor_ = 0;
  int16_t last_ = -1;
  uint32_t state_ = 1;
};

}  // namespace AmongArt
