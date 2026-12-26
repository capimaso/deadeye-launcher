// ferramenta de linha de comando para conferir o inventario num jogo de teste
#include "../core/mmcore.hpp"
#include <iostream>
using namespace mm;
int main(int argc, char** argv) {
    if (argc < 4) { std::cerr << "uso: mmcli inventario <jogo> <arquivos> <appdata>\n"; return 2; }
    Layout L; L.init(argv[4]); L.bind(argv[2]); State s; loadState(L, s); Curated c; c.build(argv[3]);
    std::cout << "zips do catalogo: " << c.zips << "\n";
    Inventory inv = inventory(L, s, c);
    std::map<std::string, int> per; for (auto& it : inv.items) if (!it.dir) per[it.owner]++;
    for (auto& kv : per) std::cout << "  " << kv.second << "\t" << kv.first << "\n";
    std::cout << "nao gerenciados:\n"; for (auto& u : inv.unmanaged) std::cout << "  " << u << "\n";
}
