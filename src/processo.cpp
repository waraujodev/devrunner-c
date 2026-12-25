#include "processo.h"
#include <QDir>
#include <QScopeGuard>
#include <string>
#include <QProcessEnvironment>

Processo::Processo(QObject *parent) : QObject(parent) {
    connect(&timer, &QTimer::timeout, this, &Processo::ler);
}

Processo::~Processo() {
    parar();
}

void Processo::liberar() {
    timer.stop();
    for (auto handle : {grupo, processo, leitura})
        if (handle) CloseHandle(handle);
    grupo = processo = leitura = nullptr;
    arquivo.close();
}

bool Processo::iniciar(const QString &pasta, const QString &comando, const QString &log, const QString &jdk,
                       bool coresSpring) {
    if (ativo()) return false;
    arquivo.setFileName(log);
    if (!arquivo.open(QIODevice::NewOnly | QIODevice::WriteOnly)) return false;
    HANDLE escrita = nullptr;
    SECURITY_ATTRIBUTES atributos{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE entrada = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                 &atributos, OPEN_EXISTING, 0, nullptr);
    auto limpar = qScopeGuard([&] {
        if (entrada != INVALID_HANDLE_VALUE) CloseHandle(entrada);
        if (escrita) CloseHandle(escrita);
        if (!processo) liberar();
    });
    grupo = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limites{};
    limites.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!grupo || entrada == INVALID_HANDLE_VALUE ||
        !SetInformationJobObject(grupo, JobObjectExtendedLimitInformation, &limites, sizeof(limites)) ||
        !CreatePipe(&leitura, &escrita, &atributos, 0) ||
        !SetHandleInformation(leitura, HANDLE_FLAG_INHERIT, 0)) return false;

    STARTUPINFOW inicio{};
    inicio.cb = sizeof(inicio);
    inicio.dwFlags = STARTF_USESTDHANDLES;
    inicio.hStdInput = entrada;
    inicio.hStdError = inicio.hStdOutput = escrita;
    PROCESS_INFORMATION info{};
    auto linha = (QStringLiteral("cmd.exe /d /v:off /s /c \"") + comando + "\"").toStdWString();
    auto dir = QDir::toNativeSeparators(pasta).toStdWString();
    wchar_t sistema[MAX_PATH]{};
    const auto tamanho = GetSystemDirectoryW(sistema, MAX_PATH);
    if (!tamanho || tamanho >= MAX_PATH) return false;
    const auto cmd = std::wstring(sistema) + L"\\cmd.exe";
    auto ambiente = QProcessEnvironment::systemEnvironment();
    // A saída capturada por pipe impede a detecção automática de cores do Spring Boot.
    if (coresSpring) ambiente.insert("SPRING_OUTPUT_ANSI_ENABLED","ALWAYS");
    if (!jdk.isEmpty()) {
        ambiente.insert("JAVA_HOME",jdk);
        ambiente.insert("PATH",jdk+"\\bin;"+ambiente.value("PATH"));
    }
    auto entradas = ambiente.toStringList();
    entradas.sort(Qt::CaseInsensitive);
    auto bloco = entradas.join(QChar::Null).toStdWString();
    bloco.push_back(0);
    if (!CreateProcessW(cmd.c_str(), linha.data(), nullptr, nullptr, TRUE,
                        CREATE_NO_WINDOW | CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT, bloco.data(), dir.c_str(), &inicio, &info))
        return false;
    auto fecharThread = qScopeGuard([&] { CloseHandle(info.hThread); });
    if (!AssignProcessToJobObject(grupo, info.hProcess) || ResumeThread(info.hThread) == DWORD(-1)) {
        TerminateProcess(info.hProcess, 1);
        CloseHandle(info.hProcess);
        return false;
    }
    processo = info.hProcess;
    interrompido = false;
    timer.start(25);
    emit iniciou();
    return true;
}

void Processo::ler() {
    char buffer[16384];
    DWORD disponivel = 0, lidos = 0;
    for (int i = 0; i < 16; ++i) {
        if (!PeekNamedPipe(leitura, nullptr, 0, nullptr, &disponivel, nullptr) || !disponivel) break;
        if (!ReadFile(leitura, buffer, qMin<DWORD>(disponivel, sizeof(buffer)), &lidos, nullptr)) break;
        if (arquivo.write(buffer, lidos) != lidos) {
            emit saida("Erro ao gravar log.");
            TerminateJobObject(grupo, 1);
            break;
        }
        emit saida(QString::fromLocal8Bit(buffer, lidos));
        if (i == 15) return;
    }
    if (WaitForSingleObject(processo, 0) != WAIT_OBJECT_0) return;
    if (PeekNamedPipe(leitura, nullptr, 0, nullptr, &disponivel, nullptr) && disponivel) return;
    DWORD codigo = 1;
    GetExitCodeProcess(processo, &codigo);
    liberar();
    emit terminou(int(codigo), interrompido ? "INTERROMPIDO" : codigo ? "ERRO" : "OK");
}

void Processo::parar() {
    if (!ativo()) return;
    interrompido = true;
    TerminateJobObject(grupo, 1);
    WaitForSingleObject(processo, 2000);
    while (ativo() && WaitForSingleObject(processo, 0) == WAIT_OBJECT_0) ler();
}
