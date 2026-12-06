file(READ "${INPUT}" DATA HEX)
string(REGEX REPLACE "(..)" "0x\\1," DATA "${DATA}")
file(WRITE "${OUTPUT}" "alignas(4) static const unsigned char ${NAME}[] = {${DATA}};\n")
