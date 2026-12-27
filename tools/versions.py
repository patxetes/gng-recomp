"""
versions.py - Versiones de Ghosts'n Goblins que sabe compilar el port.

Cada versión se define por diferencias con gngb (la base del port):
  - chips:     chips que cambian: nombre lógico (el de gngb) -> lista de trozos
               (crc32, tamaño). Si un chip lógico se reparte en varios ficheros
               (las piratas usan chips de 16 KB), se ponen todos en orden.
  - code:      conjunto de código recompilado. Versiones con el mismo programa
               del 6809 (gngbl = gngb) lo comparten y solo se compila una vez.
  - ram_code:  dirección (banco 3) de la rutina que el juego copia a RAM en 1a00
               ("ninguno" si la versión no lo hace).
  - hooks:     direcciones de los ganchos del modo dios -> (RTS al que saltar, id).
  - cross:     1 si el arma 3 es el crucifijo en vez del escudo.
  - invincible: 1 si la placa tiene el interruptor de invencibilidad de
               fábrica (DSW2 bit 7; solo makaimur, la revisión A).
  - hw:        "HW_DIAMRUN" para Diamond Run (otro juego en la misma placa).
  - hidden:    1 si no sale en la lista de versiones del menú.

Para una versión nueva, tools/find_version_data.py localiza ram_code y hooks.

Los chips se buscan por CRC en TODOS los zip de roms/, así que da igual cómo se
llamen los ficheros, si el set es "split" (solo trae lo que cambia) o si viene
dentro de una carpeta.
"""
from collections import OrderedDict

HOOK_GOD_ENEMY = 1      # colisión Arthur-enemigos
HOOK_GOD_SHOT = 2       # colisión Arthur-proyectiles enemigos
HOOK_WIDE_VISIBLE = 3   # 16:9 ampliado: objetos visibles 43 px más allá de los bordes
HOOK_DR_DEATH = 4       # Diamond Run: muerte por lo que hay encima (roca, enemigo)
HOOK_DR_DEATH_SUB = 5   # Diamond Run: muerte por lo que hay al lado (subrutina c568)
HOOK_DR_CRUSHED = 6     # Diamond Run: muerte porque su casilla ya no es suya
HOOK_CAM_MOVE = 9       # 16:9 A: paso de la cámara en esos 43 px (tras moverla, antes de dibujar columna)
HOOK_EDGE = 10          # 16:9 A: Arthur llega casi al borde de la imagen ancha (cmpd #$000A: derecha, izquierda y en el aire)
HOOK_CAM_ARTHUR = 11    # 16:9 A: con Arthur a la izquierda de la pantalla 4:3 la cámara no avanza (cmpd #$0081)
HOOK_CAM_MIN = 8        # 16:9 A: la cámara puede volver 43 px más atrás (cmpd <$58 al retroceder)

VERSIONS = OrderedDict()

VERSIONS["gngb"] = dict(
    name="WORLD 3", desc="GNGB: WORLD SET 3 (THE BASE)",
    code="gngb", ram_code=0x55D1, cross=0,
    hooks={0xF0FB: (0xF157, HOOK_GOD_ENEMY), 0xF530: (0xF5A1, HOOK_GOD_SHOT), 0x8E54: (0x8E54, HOOK_WIDE_VISIBLE), 0x8430: (0x8430, HOOK_CAM_MIN), 0x844F: (0x844F, HOOK_CAM_MOVE),
           0x81A3: (0x81A3, HOOK_CAM_ARTHUR), 0x9427: (0x9427, HOOK_EDGE), 0x944A: (0x944A, HOOK_EDGE), 0x9594: (0x9594, HOOK_EDGE)},
    chips={},
)

VERSIONS["gng"] = dict(
    name="WORLD 1", desc="GNG: WORLD SET 1",
    code="gng", ram_code=0x55D1, cross=0,
    hooks={0xF108: (0xF164, HOOK_GOD_ENEMY), 0xF53D: (0xF5AE, HOOK_GOD_SHOT), 0x8E61: (0x8E61, HOOK_WIDE_VISIBLE), 0x843D: (0x843D, HOOK_CAM_MIN), 0x845C: (0x845C, HOOK_CAM_MOVE),
           0x81B0: (0x81B0, HOOK_CAM_ARTHUR), 0x9434: (0x9434, HOOK_EDGE), 0x9457: (0x9457, HOOK_EDGE), 0x95A1: (0x95A1, HOOK_EDGE)},
    chips={
        "gg4.bin": [(0x4f94130f, 0x4000)],     # mm_c_04
        "gg3.bin": [(0x1def138a, 0x8000)],     # mm_c_03
        "gg5.bin": [(0xed28e86e, 0x8000)],     # mm_c_05
    },
)

VERSIONS["gnga"] = dict(
    name="WORLD 2", desc="GNGA: WORLD 2, JAPANESE GRAPHICS",
    code="gngb", ram_code=0x55D1, cross=1,         # el programa es el de gngb
    hooks={0xF0FB: (0xF157, HOOK_GOD_ENEMY), 0xF530: (0xF5A1, HOOK_GOD_SHOT), 0x8E54: (0x8E54, HOOK_WIDE_VISIBLE), 0x8430: (0x8430, HOOK_CAM_MIN), 0x844F: (0x844F, HOOK_CAM_MOVE),
           0x81A3: (0x81A3, HOOK_CAM_ARTHUR), 0x9427: (0x9427, HOOK_EDGE), 0x944A: (0x944A, HOOK_EDGE), 0x9594: (0x9594, HOOK_EDGE)},
    chips={
        # placa con chips de gráficos de 32 KB (dos de 16 KB dentro; gng_rom
        # indexa también las mitades). Letras y sprites de Makaimura.
        "gg1.bin": [(0x178366b4, 0x4000)],     # mjg_01.11e (mitad)
        "gg17.bin": [(0x4613afdc, 0x4000)],    # mjg_12.4n (mitad): crucifijo
        "gg14.bin": [(0x608d68d5, 0x4000)],    # mjg_10.4l (mitad)
    },
)

VERSIONS["gngc"] = dict(
    name="WORLD 4", desc="GNGC: WORLD SET 4",
    code="gngc", ram_code=0x55D1, cross=0,
    hooks={0xF028: (0xF084, HOOK_GOD_ENEMY), 0xF45D: (0xF4CE, HOOK_GOD_SHOT), 0x8CB7: (0x8CB7, HOOK_WIDE_VISIBLE), 0x8293: (0x8293, HOOK_CAM_MIN), 0x82B2: (0x82B2, HOOK_CAM_MOVE),
           0x8006: (0x8006, HOOK_CAM_ARTHUR), 0x928A: (0x928A, HOOK_EDGE), 0x92AD: (0x92AD, HOOK_EDGE), 0x93F7: (0x93F7, HOOK_EDGE)},
    chips={
        "gg4.bin": [(0x60343188, 0x4000)],                          # gng.n10
        "gg3.bin": [(0xb6b91cfb, 0x4000), (0xa5cfa928, 0x4000)],    # gng.n9 + gng.n8
        "gg5.bin": [(0xfd9a8dda, 0x4000), (0x13cf6238, 0x4000)],    # gng.n13 + gng.n12
    },
)

VERSIONS["gngt"] = dict(
    name="USA", desc="GNGT: UNITED STATES (TAITO)",
    code="gngt", ram_code=0x55E7, cross=0,
    hooks={0xF11B: (0xF177, HOOK_GOD_ENEMY), 0xF550: (0xF5C1, HOOK_GOD_SHOT), 0x8E64: (0x8E64, HOOK_WIDE_VISIBLE), 0x8440: (0x8440, HOOK_CAM_MIN), 0x845F: (0x845F, HOOK_CAM_MOVE),
           0x81B3: (0x81B3, HOOK_CAM_ARTHUR), 0x9437: (0x9437, HOOK_EDGE), 0x945A: (0x945A, HOOK_EDGE), 0x95A4: (0x95A4, HOOK_EDGE)},
    chips={
        "gg4.bin": [(0x652406f6, 0x4000)],     # mm04
        "gg3.bin": [(0xfb040b42, 0x8000)],     # mm03
        "gg5.bin": [(0x8f7cff61, 0x8000)],     # mm05
    },
)

VERSIONS["makaimur"] = dict(
    name="JAPAN A", desc="MAKAIMURA: JAPAN REVISION A",
    code="makaimur", ram_code=0x560C, cross=1, invincible=1,
    hooks={0xF04B: (0xF0AD, HOOK_GOD_ENEMY), 0xF486: (0xF4FD, HOOK_GOD_SHOT), 0x8CAB: (0x8CAB, HOOK_WIDE_VISIBLE), 0x8287: (0x8287, HOOK_CAM_MIN), 0x82A6: (0x82A6, HOOK_CAM_MOVE),
           0x7FFA: (0x7FFA, HOOK_CAM_ARTHUR), 0x927E: (0x927E, HOOK_EDGE), 0x92A1: (0x92A1, HOOK_EDGE), 0x93EB: (0x93EB, HOOK_EDGE)},
    chips={
        "gg4.bin": [(0x81e567e0, 0x4000)],     # 10n.rom
        "gg3.bin": [(0x9612d66c, 0x8000)],     # 8n.rom
        "gg5.bin": [(0x65a6a97b, 0x8000)],     # 12n.rom
        "gg17.bin": [(0x4613afdc, 0x4000)],    # gng13.n4 (crucifijo)
        "gg14.bin": [(0x608d68d5, 0x4000)],    # gng16.l4
    },
)

VERSIONS["makaimurb"] = dict(
    name="JAPAN B", desc="MAKAIMURA: JAPAN REVISION B",
    code="makaimurb", ram_code=0x560C, cross=1,
    hooks={0xF033: (0xF08F, HOOK_GOD_ENEMY), 0xF468: (0xF4D9, HOOK_GOD_SHOT), 0x8CA7: (0x8CA7, HOOK_WIDE_VISIBLE), 0x8283: (0x8283, HOOK_CAM_MIN), 0x82A2: (0x82A2, HOOK_CAM_MOVE),
           0x7FF6: (0x7FF6, HOOK_CAM_ARTHUR), 0x927A: (0x927A, HOOK_EDGE), 0x929D: (0x929D, HOOK_EDGE), 0x93E7: (0x93E7, HOOK_EDGE)},
    chips={
        "gg4.bin": [(0xf8bda78f, 0x4000)],     # mj04b.10n
        "gg3.bin": [(0x0ba14114, 0x8000)],     # mj03b.8n
        "gg5.bin": [(0x3040a574, 0x8000)],     # mj05b.12n
        "gg1.bin": [(0x178366b4, 0x4000)],     # mj01.11e: letras japonesas (como gnga)
        "gg17.bin": [(0x4613afdc, 0x4000)],    # mj17.4n (crucifijo)
        "gg14.bin": [(0x608d68d5, 0x4000)],    # mj14.4l
    },
)

VERSIONS["makaimurc"] = dict(
    name="JAPAN C", desc="MAKAIMURA: JAPAN REVISION C",
    code="makaimurc", ram_code=0x560C, cross=1,
    hooks={0xF040: (0xF09C, HOOK_GOD_ENEMY), 0xF475: (0xF4E6, HOOK_GOD_SHOT), 0x8CB4: (0x8CB4, HOOK_WIDE_VISIBLE), 0x8290: (0x8290, HOOK_CAM_MIN), 0x82AF: (0x82AF, HOOK_CAM_MOVE),
           0x8003: (0x8003, HOOK_CAM_ARTHUR), 0x9287: (0x9287, HOOK_EDGE), 0x92AA: (0x92AA, HOOK_EDGE), 0x93F4: (0x93F4, HOOK_EDGE)},
    chips={
        "gg4.bin": [(0x1294edb1, 0x4000)],     # mj04c.bin
        "gg3.bin": [(0xd343332d, 0x8000)],     # mj03c.bin
        "gg5.bin": [(0x535342c2, 0x8000)],     # mj05c.bin
        "gg17.bin": [(0x4613afdc, 0x4000)],    # gng13.n4 (crucifijo)
        "gg14.bin": [(0x608d68d5, 0x4000)],    # gng16.l4
    },
)

VERSIONS["makaimurg"] = dict(
    name="JAPAN G", desc="MAKAIMURA: JAPAN REVISION G",
    code="makaimurg", ram_code=0x560C, cross=1,
    hooks={0xF057: (0xF0B3, HOOK_GOD_ENEMY), 0xF48C: (0xF4FD, HOOK_GOD_SHOT), 0x8CB7: (0x8CB7, HOOK_WIDE_VISIBLE), 0x8293: (0x8293, HOOK_CAM_MIN), 0x82B2: (0x82B2, HOOK_CAM_MOVE),
           0x8006: (0x8006, HOOK_CAM_ARTHUR), 0x928A: (0x928A, HOOK_EDGE), 0x92AD: (0x92AD, HOOK_EDGE), 0x93F7: (0x93F7, HOOK_EDGE)},
    chips={
        "gg4.bin": [(0x757c94d3, 0x4000)],     # mj04g.bin
        "gg3.bin": [(0x61b043bb, 0x8000)],     # mj03g.bin
        "gg5.bin": [(0xf2fdccf5, 0x8000)],     # mj05g.bin
        "gg17.bin": [(0x4613afdc, 0x4000)],    # gng13.n4 (crucifijo)
        "gg14.bin": [(0x608d68d5, 0x4000)],    # gng16.l4
    },
)

VERSIONS["gngprot"] = dict(
    name="PROTOTYPE", desc="GNGPROT: PROTOTYPE (UNFINISHED)",
    code="gngprot", ram_code="ninguno", cross=0,
    hooks={0xEE38: (0xEE93, HOOK_GOD_ENEMY), 0xF123: (0xF194, HOOK_GOD_SHOT), 0x8BD5: (0x8BD5, HOOK_WIDE_VISIBLE), 0x81C2: (0x81C2, HOOK_CAM_MIN), 0x81E1: (0x81E1, HOOK_CAM_MOVE),
           0x7F35: (0x7F35, HOOK_CAM_ARTHUR), 0x91A7: (0x91A7, HOOK_EDGE), 0x91D3: (0x91D3, HOOK_EDGE), 0x9312: (0x9312, HOOK_EDGE)},
    chips={
        "gg4.bin": [(0x5d2a2c90, 0x4000)],                          # gg10n
        "gg3.bin": [(0x30eb183d, 0x4000), (0x4b5e2145, 0x4000)],    # gg9n + gg8n
        "gg5.bin": [(0x2664aae6, 0x4000), (0xc7ef4ae8, 0x4000)],    # gg13n + gg12n
        "gg2.bin": [(0x55cfb196, 0x8000)],     # gg14h: el mismo sonido que gngbl
        "gg6.bin": [(0x7b9899bc, 0x4000)],     # gg1b  (fondos distintos)
        "gg7.bin": [(0x03a96d9b, 0x4000)],     # gg3b
        "gg8.bin": [(0x7314d095, 0x4000)],     # gg1c
        "gg9.bin": [(0x7a158323, 0x4000)],     # gg3c
        "gg10.bin": [(0xdad8dd2f, 0x4000)],    # gg1e
        "gg11.bin": [(0x68db22c8, 0x4000)],    # gg3e
        "gg16.bin": [(0xe61437b1, 0x4000)],    # gg3l (sprites algo distintos)
        "gg13.bin": [(0xd589caeb, 0x4000)],    # gg3n
        "gg17.bin": [(0x49cf81b4, 0x4000)],    # gg4l
        "gg14.bin": [(0xd5aff5a7, 0x4000)],    # gg4n
        "tbp24s10.14k": [], "63s141.2e": [],   # no los trae (y el port no los usa)
    },
)

VERSIONS["gngbl"] = dict(
    name="BOOTLEG CROSS", desc="GNGBL: BOOTLEG WITH A CROSS",
    code="gngb", ram_code=0x55D1, cross=1,       # el programa es el de gngb
    hooks={0xF0FB: (0xF157, HOOK_GOD_ENEMY), 0xF530: (0xF5A1, HOOK_GOD_SHOT), 0x8E54: (0x8E54, HOOK_WIDE_VISIBLE), 0x8430: (0x8430, HOOK_CAM_MIN), 0x844F: (0x844F, HOOK_CAM_MOVE),
           0x81A3: (0x81A3, HOOK_CAM_ARTHUR), 0x9427: (0x9427, HOOK_EDGE), 0x944A: (0x944A, HOOK_EDGE), 0x9594: (0x9594, HOOK_EDGE)},
    chips={
        # mismo programa que gngb, repartido en chips de 16 KB
        "gg4.bin": [(0x66606beb, 0x4000)],                          # 5.84490.10n
        "gg3.bin": [(0x527f5c39, 0x4000), (0x1c5175d5, 0x4000)],    # 4.84490.9n + 3.84490.8n
        "gg5.bin": [(0xfd9a8dda, 0x4000), (0xc83dbd10, 0x4000)],    # 7.84490.13n + 6.84490.12n
        "gg2.bin": [(0x55cfb196, 0x8000)],     # 2.8529.13h: sonido distinto
        "gg17.bin": [(0x4613afdc, 0x4000)],    # 19.84472.4n (crucifijo)
        "gg14.bin": [(0x608d68d5, 0x4000)],    # 16.84472.4l
        "tbp24s10.14k": [], "63s141.2e": [],   # no los trae (y el port no los usa)
    },
)

VERSIONS["gngbla"] = dict(
    name="BOOTLEG (A)", desc="GNGBLA: COPY OF GNG WITH CROSS",
    code="gng", ram_code=0x55D1, cross=1,          # el programa es el de gng
    hooks={0xF108: (0xF164, HOOK_GOD_ENEMY), 0xF53D: (0xF5AE, HOOK_GOD_SHOT), 0x8E61: (0x8E61, HOOK_WIDE_VISIBLE), 0x843D: (0x843D, HOOK_CAM_MIN), 0x845C: (0x845C, HOOK_CAM_MOVE),
           0x81B0: (0x81B0, HOOK_CAM_ARTHUR), 0x9434: (0x9434, HOOK_EDGE), 0x9457: (0x9457, HOOK_EDGE), 0x95A1: (0x95A1, HOOK_EDGE)},
    chips={
        # copia exacta de gng; el zip no trae el chip de 4000-7fff (lo pone gng.zip)
        "gg4.bin": [(0x4f94130f, 0x4000)],     # mm_c_04 de gng
        "gg3.bin": [(0x08322bef, 0x4000), (0xb6582167, 0x4000)],    # 4.9n + 5.8n
        "gg5.bin": [(0xfd9a8dda, 0x4000), (0xf32c2e55, 0x4000)],    # 1.13n + 2.12n
        "gg17.bin": [(0x4613afdc, 0x4000)],    # 13.n4 (crucifijo)
        "gg14.bin": [(0x608d68d5, 0x4000)],    # 16.l4
    },
)

VERSIONS["gngblita"] = dict(
    name="BOOTLEG ITALY", desc="GNGBLITA: GNG, HARDER",
    code="gngblita", ram_code=0x55D1, cross=0,
    hooks={0xF108: (0xF164, HOOK_GOD_ENEMY), 0xF53D: (0xF5AE, HOOK_GOD_SHOT), 0x8E61: (0x8E61, HOOK_WIDE_VISIBLE), 0x843D: (0x843D, HOOK_CAM_MIN), 0x845C: (0x845C, HOOK_CAM_MOVE),
           0x81B0: (0x81B0, HOOK_CAM_ARTHUR), 0x9434: (0x9434, HOOK_EDGE), 0x9457: (0x9457, HOOK_EDGE), 0x95A1: (0x95A1, HOOK_EDGE)},
    chips={
        "gg4.bin": [(0x4859d068, 0x4000)],     # 3: mm_c_04 de gng con 12 bytes cambiados
        "gg3.bin": [(0x233a4589, 0x8000)],     # 4-5
        "gg5.bin": [(0xed28e86e, 0x8000)],     # 1-2 = mm_c_05 de gng
    },
)

VERSIONS["makaimurbbl"] = dict(
    name="BOOTLEG JAPAN", desc="MAKAIMURBBL: COPY OF JAPAN B",
    code="makaimurb", ram_code=0x560C, cross=0,     # copia exacta del programa de makaimurb
    hooks={0xF033: (0xF08F, HOOK_GOD_ENEMY), 0xF468: (0xF4D9, HOOK_GOD_SHOT), 0x8CA7: (0x8CA7, HOOK_WIDE_VISIBLE), 0x8283: (0x8283, HOOK_CAM_MIN), 0x82A2: (0x82A2, HOOK_CAM_MOVE),
           0x7FF6: (0x7FF6, HOOK_CAM_ARTHUR), 0x927A: (0x927A, HOOK_EDGE), 0x929D: (0x929D, HOOK_EDGE), 0x93E7: (0x93E7, HOOK_EDGE)},
    chips={
        "gg4.bin": [(0xf8bda78f, 0x4000)],                          # gg5.bin
        "gg3.bin": [(0xac0b25fb, 0x4000), (0x762b5af0, 0x4000)],    # gg4.bin + gg3.bin
        "gg5.bin": [(0xfd9a8dda, 0x4000), (0x2e44634f, 0x4000)],    # gg7.bin + gg6.bin
        # sprites y letras como gng/gngb: escudo en vez de crucifijo (según MAME,
        # sus sprites son los de gng; su zip no los trae y los toma del padre)
    },
)

# Diamond Run (KH Video, 1989): otro juego hecho sobre la placa de Ghosts'n
# Goblins. Es el huevo de pascua: sale en la lista si se compila con su ROM
# (y al arrancar se avisa en la pantalla de carga). Chips según el driver gng.cpp de MAME
# (set diamrun): d3o va donde gg4, d3 donde gg3 y d5o donde gg5 (d5 no se usa);
# el sonido (d2) y las PROM son las de gngb.
VERSIONS["diamrun"] = dict(
    name="DIAMOND RUN", desc="DIAMRUN: DIAMOND RUN (KH VIDEO)",
    code="diamrun", ram_code="ninguno", cross=0, hw="HW_DIAMRUN", hidden=0,
    # Modo dios: las tres comprobaciones que llevan a la muerte (c860).
    # c489-c49b saltan a c49f si encima hay una roca o un enemigo; c568-c57c
    # (subrutina) salta a c588 -> c49f por lo de al lado; c54a: su casilla no
    # es la suya (aplastado). Con el modo dios se sigue como si nada.
    hooks={0xC49F: (0xC4A8, HOOK_DR_DEATH), 0xC588: (0xC57E, HOOK_DR_DEATH_SUB),
           0xC54E: (0xC551, HOOK_DR_CRUSHED)},
    chips={
        "gg4.bin": [(0xba4bf9f1, 0x4000)],     # d3o (4000-5fff: página 4)
        "gg3.bin": [(0xf436d6fa, 0x8000)],     # d3
        "gg5.bin": [(0xae58bd3a, 0x8000)],     # d5o (páginas 0-3)
        "gg1.bin": [(0x3a24e504, 0x4000)],     # d1: letras
        "gg11.bin": [(0x754357d7, 0x4000)],    # d11
        "gg10.bin": [(0x7531edcd, 0x4000)],    # d10
        "gg9.bin": [(0x22eeca08, 0x4000)],     # d9
        "gg8.bin": [(0x6b61be60, 0x4000)],     # d8
        "gg7.bin": [(0xfd595274, 0x4000)],     # d7
        "gg6.bin": [(0x7f51dcd2, 0x4000)],     # d6
        "gg17.bin": [(0x8164b005, 0x4000)],    # d17: sprites, planos 1-2
        "gg14.bin": [(0x6f132163, 0x4000)],    # d14: sprites, planos 3-4
        "gg16.bin": [], "gg15.bin": [], "gg13.bin": [], "gg12.bin": [],   # no los lleva
    },
)
