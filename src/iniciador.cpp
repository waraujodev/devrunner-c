#include <windows.h>
#include <compressapi.h>
#include <objbase.h>
#include <filesystem>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;

static void extrair(HMODULE modulo, HRSRC recurso, DECOMPRESSOR_HANDLE descompressor, const fs::path &pasta) {
    auto dados = static_cast<const wchar_t*>(LockResource(LoadResource(modulo,recurso)));
    size_t tamanho = SizeofResource(modulo,recurso);
    if (!dados || tamanho<sizeof(wchar_t)) throw std::runtime_error("Recurso inválido");
    size_t caracteres = wcsnlen(dados,tamanho/sizeof(wchar_t));
    size_t cabecalho = (caracteres+1)*sizeof(wchar_t);
    if (!caracteres || cabecalho>tamanho) throw std::runtime_error("Nome inválido");
    fs::path nome(std::wstring(dados,caracteres));
    if (nome.has_root_path() || nome.lexically_normal()!=nome || *nome.begin()==".." ||
        nome.native().find(L':')!=std::wstring::npos) throw std::runtime_error("Caminho inválido");
    auto destino = pasta/nome;
    fs::create_directories(destino.parent_path());
    std::ofstream arquivo(destino,std::ios::binary);
    arquivo.exceptions(std::ios::failbit | std::ios::badbit);
    if (tamanho>cabecalho) {
        auto bytes = reinterpret_cast<const BYTE*>(dados)+cabecalho;
        SIZE_T total = 0;
        Decompress(descompressor,bytes,tamanho-cabecalho,nullptr,0,&total);
        std::vector<char> saida(total);
        if (!total || !Decompress(descompressor,bytes,tamanho-cabecalho,saida.data(),total,&total))
            throw std::runtime_error("Falha ao descompactar");
        arquivo.write(saida.data(),total);
    }
    arquivo.close();
}

static DWORD executar(const fs::path &pasta) {
    auto exe = pasta/L"bin"/L"DevRunnerc.exe";
    auto linha = L"\""+exe.wstring()+L"\"";
    STARTUPINFOW inicio{};
    inicio.cb = sizeof(inicio);
    PROCESS_INFORMATION processo{};
    if (!CreateProcessW(exe.c_str(),linha.data(),nullptr,nullptr,FALSE,0,nullptr,exe.parent_path().c_str(),&inicio,&processo))
        throw std::runtime_error("Falha ao executar");
    CloseHandle(processo.hThread);
    DWORD codigo = 1;
    WaitForSingleObject(processo.hProcess,INFINITE);
    GetExitCodeProcess(processo.hProcess,&codigo);
    CloseHandle(processo.hProcess);
    return codigo;
}

int WINAPI wWinMain(HINSTANCE modulo,HINSTANCE,PWSTR,int) {
    fs::path pasta;
    DECOMPRESSOR_HANDLE descompressor = nullptr;
    DWORD codigo = 1;
    try {
        GUID id{};
        wchar_t nome[40]{};
        if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id,nome,40))
            throw std::runtime_error("Falha ao gerar identificador");
        auto destino = fs::temp_directory_path()/(std::wstring(L"DevRunnerc-")+nome);
        if (!fs::create_directory(destino)) throw std::runtime_error("Pasta indisponível");
        pasta = destino;
        if (!CreateDecompressor(COMPRESS_ALGORITHM_XPRESS_HUFF,nullptr,&descompressor))
            throw std::runtime_error("Falha ao iniciar descompactação");
        for (int i=1;i<=65535;++i) {
            auto recurso = FindResourceW(modulo,MAKEINTRESOURCEW(i),L"DEVRUNNER");
            if (!recurso) break;
            extrair(modulo,recurso,descompressor,pasta);
        }
        SetEnvironmentVariableW(L"DEVRUNNERC_PORTATIL",L"1");
        codigo = executar(pasta);
    } catch (const std::exception &) {
        MessageBoxW(nullptr,L"Não foi possível extrair ou iniciar o DevRunnerc. Confira o espaço e a permissão de acesso à pasta temporária.",
                    L"DevRunnerc portátil",MB_ICONERROR);
    }
    if (descompressor) CloseDecompressor(descompressor);
    std::error_code erro;
    if (!pasta.empty()) fs::remove_all(pasta,erro);
    return int(codigo);
}
