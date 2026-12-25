#include <windows.h>
#include <compressapi.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

namespace fs = std::filesystem;

static std::vector<char> compactar(COMPRESSOR_HANDLE compressor, const fs::path &arquivo) {
    std::ifstream entrada(arquivo, std::ios::binary);
    std::vector<char> dados(fs::file_size(arquivo));
    if (!entrada.read(dados.data(), dados.size())) throw std::runtime_error("Falha ao ler arquivo");
    if (dados.empty()) return {};
    SIZE_T tamanho = 0;
    Compress(compressor, dados.data(), dados.size(), nullptr, 0, &tamanho);
    std::vector<char> saida(tamanho);
    if (!tamanho || !Compress(compressor,dados.data(),dados.size(),saida.data(),tamanho,&tamanho))
        throw std::runtime_error("Falha ao compactar arquivo");
    saida.resize(tamanho);
    return saida;
}

int wmain(int argc, wchar_t **argv) {
    if (argc != 4) return 1;
    const fs::path pasta(argv[2]), destino(argv[3]);
    const fs::path temporario = destino.wstring()+L".tmp";
    HANDLE recursos = nullptr;
    COMPRESSOR_HANDLE compressor = nullptr;
    try {
        for (auto nome : {"bin/DevRunnerc.exe","bin/Qt6Core.dll","plugins/platforms/qwindows.dll","plugins/sqldrivers/qsqlite.dll"})
            if (!fs::is_regular_file(pasta/nome)) throw std::runtime_error(nome);
        fs::copy_file(argv[1],temporario,fs::copy_options::overwrite_existing);
        recursos = BeginUpdateResourceW(temporario.c_str(),FALSE);
        if (!recursos || !CreateCompressor(COMPRESS_ALGORITHM_XPRESS_HUFF,nullptr,&compressor))
            throw std::runtime_error("Falha ao preparar pacote");

        // Cada entrada contém o caminho UTF-16 terminado em zero e os dados compactados.
        WORD id = 1;
        for (const auto &item : fs::recursive_directory_iterator(pasta)) {
            if (!item.is_regular_file()) continue;
            auto nome = item.path().lexically_relative(pasta).wstring();
            auto dados = compactar(compressor,item.path());
            auto inicio = reinterpret_cast<const char*>(nome.c_str());
            dados.insert(dados.begin(),inicio,inicio+(nome.size()+1)*sizeof(wchar_t));
            if (!UpdateResourceW(recursos,L"DEVRUNNER",MAKEINTRESOURCEW(id++),0,dados.data(),DWORD(dados.size())))
                throw std::runtime_error("Falha ao incluir arquivo");
        }
        CloseCompressor(compressor);
        compressor = nullptr;
        auto handle = recursos;
        recursos = nullptr;
        if (!EndUpdateResourceW(handle,FALSE) ||
            !MoveFileExW(temporario.c_str(),destino.c_str(),MOVEFILE_REPLACE_EXISTING))
            throw std::runtime_error("Falha ao finalizar o executável portátil");
        std::wcout << destino << std::endl;
        return 0;
    } catch (const std::exception &erro) {
        if (compressor) CloseCompressor(compressor);
        if (recursos) EndUpdateResourceW(recursos,TRUE);
        std::cerr << erro.what() << std::endl;
        return 1;
    }
}
