import json
import re

CPP_KEYWORDS = {
    "case", "class", "default", "delete", "do", "else", "enum", "explicit",
    "export", "for", "friend", "goto", "if", "inline", "int", "new", "operator",
    "private", "protected", "public", "return", "struct", "switch", "template",
    "this", "throw", "try", "union", "using", "virtual", "void", "while"
}

def sanitize_name(name: str) -> str:
    clean = name.strip().replace("-", "_").replace(" ", "_").lower()
    if clean[0].isdigit():
        clean = f"icon_{clean}"
    if clean in CPP_KEYWORDS:
        clean = f"{clean}_icon"
    return clean

def main():
    with open("Lucide.json", "r", encoding="utf-8") as f:
        data = json.load(f)

    icons = []
    max_code = 0

    for name, info in data.items():
        var_name = sanitize_name(name)
        
        # Estrae il decimale da "&#58757;" oppure converte l'esadecimale "\\e585"
        raw_unicode = info.get("unicode", "")
        match = re.search(r"\d+", raw_unicode)
        if match:
            code = int(match.group(0))
        else:
            hex_str = info.get("encodedCode", "").replace("\\", "").lstrip("e")
            code = int(hex_str, 16)

        icons.append((var_name, code))
        if code > max_code:
            max_code = code

    # uint16_t copre fino a 65535 (il range Unicode PUA standard di Lucide rientra qui)
    int_type = "uint16_t" if max_code <= 0xFFFF else "uint32_t"

    output = [
        "#pragma once",
        "",
        "#include <cstdint>",
        "",
        "namespace qui {",
        "",
        f"    enum struct Lucide : {int_type} {{"
    ]

    for var_name, code in icons:
        output.append(f"        {var_name} = {code},")

    output.append("    };")
    output.append("")
    output.append("}")

    with open("Lucide.hpp", "w", encoding="utf-8") as f:
        f.write("\n".join(output))

    print(f"Generato 'Lucide.hpp' con {len(icons)} icone (tipo: {int_type}).")

if __name__ == "__main__":
    main()