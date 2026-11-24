#pragma once

class MaterialColor
{
public:
    static MaterialColor **colors;
		   
    static MaterialColor *none;
    static MaterialColor *grass;
    static MaterialColor *sand;
    static MaterialColor *cloth;
    static MaterialColor *fire;
    static MaterialColor *ice;
    static MaterialColor *metal;
    static MaterialColor *plant;
    static MaterialColor *snow;
    static MaterialColor *clay;
    static MaterialColor *dirt;
    static MaterialColor *stone;
    static MaterialColor *water;
    static MaterialColor *wood;
    static MaterialColor *emerald;
    static MaterialColor *quartz;
    static MaterialColor *colorOrange;
    static MaterialColor *colorMagenta;
    static MaterialColor *colorLightBlue;
    static MaterialColor *colorYellow;
    static MaterialColor *colorLightGreen;
    static MaterialColor *colorPink;
    static MaterialColor *colorGrey;
    static MaterialColor *colorSilver;
    static MaterialColor *colorCyan;
    static MaterialColor *colorPurple;
    static MaterialColor *colorBlue;
    static MaterialColor *colorBrown;
    static MaterialColor *colorGreen;
    static MaterialColor *colorRed;
    static MaterialColor *colorBlack;
    static MaterialColor *gold;
    static MaterialColor *diamond;
    static MaterialColor *lapis;
    static MaterialColor *podzol;
    static MaterialColor *nether;
    static MaterialColor *terracottaWhite;
    static MaterialColor *terracottaOrange;
    static MaterialColor *terracottaMagenta;
    static MaterialColor *terracottaLightBlue;
    static MaterialColor *terracottaYellow;
    static MaterialColor *terracottaLightGreen;
    static MaterialColor *terracottaPink;
    static MaterialColor *terracottaGrey;
    static MaterialColor *terracottaSilver;
    static MaterialColor *terracottaCyan;
    static MaterialColor *terracottaPurple;
    static MaterialColor *terracottaBlue;
    static MaterialColor *terracottaBrown;
    static MaterialColor *terracottaGreen;
    static MaterialColor *terracottaRed;
    static MaterialColor *terracottaBlack;
    static const int COUNT = 52;
    static MaterialColor *forTile(int tile, int data);

	static void staticCtor();

public:
    eMinecraftColour col;
    int id;

private:
	MaterialColor(int id, eMinecraftColour col);
};
