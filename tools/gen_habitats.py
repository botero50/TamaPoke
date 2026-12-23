#!/usr/bin/env python3
"""Every Pokemon's own place, the "Default background": writes habitats.h.

    python tools/gen_habitats.py

The 36 pictures are the ones painted for Tamanimals (the owner's own project,
same engine): /mons/habNN.bin on the SD card. They hold no creatures, so only the
table of who lives where is ours. A species' home comes from the hand lists below,
otherwise from its types (read from the generated dex.h).
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FIRST = 10  # the firmware's scenery number of habitat 0 (0..9 are the spooky sceneries)

# key: what moves over the picture (habfx.h). The ORDER is the file number.
HABITATS = [
    ('savanna', 'SWAY BIRDS'), ('jungle', 'SWAY LEAVES FIREFLIES'), ('amazon', 'SWAY GLINT BIRDS'),
    ('forest', 'SWAY LEAVES FIREFLIES'), ('bamboo', 'SWAY LEAVES'), ('desert', 'SAND'),
    ('canyon', 'SAND BIRDS'), ('mountains', 'SWAY BIRDS'), ('paramo', 'SWAY BIRDS'), ('snow', 'SNOW'),
    ('polar', 'SNOW GLINT'), ('ocean', 'WAVE BUBBLES'), ('deepsea', 'WAVE BUBBLES'),
    ('freshwater', 'WAVE BUBBLES'), ('river', 'SWAY GLINT BIRDS'), ('lake', 'SWAY GLINT BIRDS'),
    ('swamp', 'SWAY GLINT FIREFLIES'), ('coast', 'GLINT BIRDS'), ('sky', 'BIRDS'),
    ('grassland', 'SWAY BIRDS'), ('steppe', 'SWAY BIRDS'), ('cave', 'DUST'), ('kopje', 'SWAY BIRDS'),
    ('iceage', 'SNOW'), ('prehistoric', 'SWAY BIRDS'), ('temple', 'SWAY DUST'), ('greek', 'SWAY BIRDS'),
    ('egypt', 'SAND GLINT'), ('nordic', 'SNOW GLINT'), ('japan', 'SWAY PETALS'), ('volcano', 'EMBERS'),
    ('colombia', 'SWAY BIRDS FIREFLIES'), ('loch', 'SWAY GLINT BIRDS'), ('city', 'BIRDS'),
    ('carnival', 'CONFETTI'), ('underworld', 'EMBERS DUST'),
]

# Species whose home the types alone get wrong. A name may appear once.
HAND = {
    'savanna': 'PONYTA RAPIDASH TAUROS KANGASKHAN DONPHAN PHANPY GIRAFARIG STANTLER MILTANK '
               'SHINX LUXIO LUXRAY LITLEO PYROAR BOUFFALANT ZEBSTRIKA BLITZLE RHYHORN',
    'jungle': 'CATERPIE METAPOD BUTTERFREE BELLSPROUT WEEPINBELL VICTREEBEL EXEGGCUTE EXEGGUTOR '
              'TANGELA SCYTHER PINSIR HERACROSS AIPOM AMBIPOM TREECKO GROVYLE SCEPTILE SLAKOTH '
              'VIGOROTH SLAKING CARNIVINE TROPIUS CHIMCHAR MONFERNO INFERNAPE PANSAGE SIMISAGE '
              'PANSEAR SIMISEAR PANPOUR SIMIPOUR ORANGURU PASSIMIAN COMFEY FOMANTIS LURANTIS',
    'amazon': 'BULBASAUR IVYSAUR VENUSAUR SEVIPER ROWLET DARTRIX HAWLUCHA',
    'bamboo': 'PANCHAM PANGORO TEDDIURSA',
    'desert': 'SANDSHREW SANDSLASH TRAPINCH VIBRAVA FLYGON CACNEA CACTURNE HIPPOPOTAS HIPPOWDON '
              'SANDILE KROKOROK KROOKODILE MARACTUS HELIOPTILE HELIOLISK DARUMAKA DARMANITAN',
    'canyon': 'CUBONE MAROWAK ONIX STEELIX LARVITAR PUPITAR SKARMORY GLIGAR GLISCOR RUFFLET BRAVIARY '
              'VULLABY MANDIBUZZ ROCKRUFF LYCANROC',
    'paramo': 'SHAYMIN SKIDDO GOGOAT MAREEP FLAAFFY AMPHAROS SWABLU ALTARIA',
    'snow': 'DELIBIRD CUBCHOO BEARTIC SNOVER ABOMASNOW SNEASEL WEAVILE SWINUB PILOSWINE',
    'polar': 'SEEL DEWGONG SPHEAL SEALEO WALREIN PIPLUP PRINPLUP EMPOLEON LAPRAS ARTICUNO REGICE',
    'deepsea': 'CHINCHOU LANTURN CLAMPERL HUNTAIL GOREBYSS RELICANTH LUVDISC KYOGRE FINNEON LUMINEON '
               'FRILLISH JELLICENT ALOMOMOLA SKRELP DRAGALGE CLAUNCHER CLAWITZER DHELMISE',
    'freshwater': 'MAGIKARP GOLDEEN SEAKING FEEBAS BARBOACH WHISCASH BASCULIN SQUIRTLE WARTORTLE '
                  'BLASTOISE TOTODILE CROCONAW FERALIGATR MUDKIP MARSHTOMP SWAMPERT',
    'river': 'PSYDUCK GOLDUCK SLOWPOKE SLOWBRO SLOWKING WOOPER QUAGSIRE BUIZEL FLOATZEL BIDOOF BIBAREL '
             'CORPHISH CRAWDAUNT DEWOTT OSHAWOTT SAMUROTT',
    'lake': 'MARILL AZUMARILL AZURILL SURSKIT LOTAD LOMBRE LUDICOLO DUCKLETT SWANNA SUICUNE UXIE MESPRIT AZELF '
            'DRATINI DRAGONAIR MILOTIC',
    'swamp': 'POLIWAG POLIWHIRL POLIWRATH POLITOED EKANS ARBOK GULPIN SWALOT STUNFISK TYMPOLE PALPITOAD '
             'SEISMITOAD FROAKIE FROGADIER GRENINJA CROAGUNK TOXICROAK YANMA YANMEGA',
    'coast': 'KRABBY KINGLER WINGULL PELIPPER STARYU STARMIE SHELLDER CLOYSTER CORSOLA BINACLE BARBARACLE '
             'WIMPOD GOLISOPOD PYUKUMUKU SANDYGAST PALOSSAND',
    'sky': 'DRAGONITE RAYQUAZA LUGIA HOOH JIRACHI TORNADUS THUNDURUS LANDORUS LUNALA CASTFORM '
           'DRIFLOON DRIFBLIM',
    'grassland': 'EEVEE SNUBBULL GRANBULL ODDISH GLOOM VILEPLUME BELLOSSOM SUNKERN SUNFLORA HOPPIP SKIPLOOM '
                 'JUMPLUFF CHIKORITA BAYLEEF MEGANIUM RALTS KIRLIA GARDEVOIR FLABEBE FLOETTE FLORGES',
    'steppe': 'DODUO DODRIO ZIGZAGOON LINOONE KECLEON HOUNDOUR HOUNDOOM',
    'cave': 'ZUBAT GOLBAT CROBAT GEODUDE GRAVELER GOLEM DIGLETT DUGTRIO WHISMUR LOUDRED EXPLOUD SABLEYE '
            'MAWILE ARON LAIRON AGGRON ROGGENROLA BOLDORE GIGALITH WOOBAT SWOOBAT NOIBAT NOIVERN CARBINK DIANCIE',
    'kopje': 'MEOWTH PERSIAN MANKEY PRIMEAPE SKITTY DELCATTY',
    'iceage': 'MAMOSWINE REGIGIGAS AMAURA AURORUS',
    'prehistoric': 'OMANYTE OMASTAR KABUTO KABUTOPS AERODACTYL LILEEP CRADILY ANORITH ARMALDO CRANIDOS '
                   'RAMPARDOS SHIELDON BASTIODON TIRTOUGA CARRACOSTA ARCHEN ARCHEOPS TYRUNT TYRANTRUM GROUDON',
    'temple': 'UNOWN BALTOY CLAYDOL REGIROCK REGISTEEL GOLETT GOLURK SIGILYPH NATU XATU MEW CELEBI ZYGARDE',
    'greek': 'ARCEUS MELOETTA VIRIZION COBALION TERRAKION KELDEO',
    'egypt': 'YAMASK COFAGRIGUS',
    'nordic': 'WAILMER WAILORD BERGMITE AVALUGG',
    'japan': 'VULPIX NINETALES SHROOMISH FARFETCHD TYROGUE HITMONLEE HITMONCHAN HITMONTOP MACHOP MACHOKE MACHAMP '
             'MEDITITE MEDICHAM MIENFOO MIENSHAO SAWK THROH CHERUBI CHERRIM SENTRET FURRET KARTANA',
    'volcano': 'MOLTRES ENTEI HEATRAN VOLCANION SLUGMA MAGCARGO NUMEL CAMERUPT MAGBY MAGMAR MAGMORTAR TURTONATOR',
    'colombia': 'COMBEE VESPIQUEN CUTIEFLY RIBOMBEE TAILLOW SPINARAK',
    'loch': 'HORSEA SEADRA KINGDRA GYARADOS',
    'city': 'PIKACHU PICHU RAICHU GRIMER MUK KOFFING WEEZING TRUBBISH GARBODOR MAGNEMITE MAGNETON MAGNEZONE '
            'VOLTORB ELECTRODE PORYGON PORYGON2 PORYGONZ ROTOM KLINK KLANG KLINKLANG MINCCINO CINCCINO PURRLOIN '
            'LIEPARD GLAMEOW PURUGLY KLEFKI',
    'carnival': 'DITTO LEDYBA LEDIAN SPINDA PLUSLE MINUN PACHIRISU CHATOT MRMIME MIMEJR SMEARGLE VICTINI HOOPA '
                'ORICORIO MAGEARNA MARSHADOW',
    'underworld': 'DARKRAI GIRATINA CRESSELIA YVELTAL SPIRITOMB NECROZMA',
}

# primary type -> home, when nothing else says
BY_TYPE = {
    'NORMAL': 'grassland', 'FIRE': 'volcano', 'WATER': 'ocean', 'ELECTRIC': 'city', 'GRASS': 'forest',
    'ICE': 'snow', 'FIGHTING': 'mountains', 'POISON': 'swamp', 'GROUND': 'desert', 'FLYING': 'sky',
    'PSYCHIC': 'temple', 'BUG': 'forest', 'ROCK': 'canyon', 'GHOST': 'underworld', 'DRAGON': 'mountains',
    'DARK': 'cave', 'STEEL': 'cave', 'FAIRY': 'japan',
}


def read_dex():
    """[(name, type1, type2)] in dex order, from the generated dex.h."""
    text = open(os.path.join(ROOT, 'dex.h'), encoding='utf-8').read()
    rows = re.findall(r'\{ "([^"]*)",[^\n]*?, T_(\w+), T_(\w+) \},', text)
    return rows


def key(name):
    return re.sub(r'[^A-Z0-9]', '', name.upper())


def home_by_type(t1, t2):
    if t2 == 'FLYING' and t1 not in ('WATER', 'ICE', 'GHOST', 'FIRE'):
        return 'sky'
    if t1 == 'WATER':
        return {'ICE': 'polar', 'GROUND': 'swamp', 'GRASS': 'lake', 'POISON': 'ocean', 'BUG': 'lake',
                'FLYING': 'coast', 'ROCK': 'coast', 'PSYCHIC': 'lake', 'GHOST': 'deepsea'}.get(t2, 'ocean')
    if t2 == 'WATER':
        return 'lake'
    if t1 == 'ROCK' and t2 == 'GROUND':
        return 'cave'
    if t1 == 'ICE' or t2 == 'ICE':
        return 'snow'
    return BY_TYPE[t1]


def assign(rows):
    index = {key(n): i for i, (n, _, _) in enumerate(rows, 1)}
    hand = {}
    for place, names in HAND.items():
        for n in names.split():
            if key(n) not in index:
                sys.exit('unknown species in HAND[%s]: %s' % (place, n))
            hand.setdefault(index[key(n)], place)
    return [hand.get(i) or home_by_type(t1, t2) for i, (_, t1, t2) in enumerate(rows, 1)]


def main():
    rows = read_dex()
    count = int(re.search(r'#define DEX_COUNT (\d+)', open(os.path.join(ROOT, 'dex.h')).read()).group(1))
    if len(rows) != count:
        sys.exit('read %d species from dex.h, expected %d' % (len(rows), count))
    order = [k for k, _ in HABITATS]
    homes = assign(rows)
    values = [0] + [FIRST + order.index(h) for h in homes]
    fx = ', '.join(' | '.join('HFX_' + f for f in v.split()) for _, v in HABITATS)
    lines = ['#pragma once',
             '// GENERATED by tools/gen_habitats.py - do not edit',
             "// Each species' own place, the \"Default background\": habitat NN = value - 10, the picture",
             '// /mons/habNN.bin. Habitats: ' + ', '.join(order) + '.',
             '#define HABITAT_FIRST %d' % FIRST,
             '#define HABITAT_COUNT %d' % len(HABITATS),
             '// what moves over each habitat (habfx.h)',
             '#define HABITAT_FX_TABLE { %s }' % fx,
             'static const uint8_t HABITAT_OF[%d] = {' % len(values)]
    for i in range(0, len(values), 20):
        lines.append('  ' + ' '.join('%d,' % v for v in values[i:i + 20]))
    lines.append('};')
    open(os.path.join(ROOT, 'habitats.h'), 'w', newline='\n').write('\n'.join(lines) + '\n')
    used = {h: homes.count(h) for h in order}
    print('habitats.h: %d species' % count)
    print(', '.join('%s %d' % (h, used[h]) for h in order))


if __name__ == '__main__':
    main()
