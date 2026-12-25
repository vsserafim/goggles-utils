// usb_network.h: the goggles USB network, the same for LiveView and for VTX: how it is, and how to set
// and remove the PC address on it.

#pragma once

#include "language.h"

#include <cfgmgr32.h>
#include <iphlpapi.h>
#include <objbase.h>
#include <shellapi.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "cfgmgr32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")

inline const char* OCULOS = "192.168.60.2";

// --- The goggles USB network ----------------------------------------------------------------
//
// The goggles answer at 192.168.60.2 through the RNDIS adapter that Windows shows while they are
// on USB (USB\VID_2CA3&PID_0020, "Remote NDIS based Internet Sharing Device"), and they do not hand
// out addresses: the PC needs a fixed one on it, 192.168.60.1/30, with no gateway, so that only 192.168.60.0
// to 192.168.60.3 go over the cable and the rest of 192.168.60.x keeps going to any other network. It is
// what Goggle 3 LiveView sets; VisorSim's "Set up USB network" sets /24. Setting up and undoing require an
// administrator, and the only elevated program is Windows netsh, by its full path, with the command
// line that UAC shows. Undoing returns the adapter to automatic (DHCP), the Windows default, in which
// the goggles are out of reach.

inline const char* PC_NA_REDE_USB = "192.168.60.1";
inline const char* MASCARA_REDE_USB = "255.255.255.252";  // the /30
inline constexpr int PREFIXO_REDE_USB = 30;
inline const wchar_t* PNP_OCULOS = L"USB\\VID_2CA3&PID_0020";

struct EnderecoIPv4 {
    enum Dad { PRONTO, CONFERINDO, DUPLICADO };  // Windows checks that no one else on the cable uses it
    std::string ip;
    int prefixo = 0;
    Dad dad = PRONTO;
};

struct AdaptadorIPv4 {
    std::wstring nome;  // the Windows one, such as "Ethernet 2"
    int indice = 0;     // that of the IPv4 interface, which netsh accepts in name=
    bool oculos = false, dhcp = false;
    std::vector<EnderecoIPv4> enderecos;
};

// The goggles as a USB device, which exists even when Windows does not get to show their network.
struct DispositivoUsb {
    bool presente = false;
    int problema = 0;  // the Device Manager code, or 0
};

struct RedeUsb {
    enum Estado { SEM_OCULOS, PRONTA, CONFERINDO, A_CONFIGURAR, CONFLITO, SEM_REDE };
    Estado estado = SEM_OCULOS;
    int indice = 0;            // the goggles interface
    bool configurada = false;  // with the fixed 192.168.60.1/30: what can be undone
    std::string texto;
    std::string motivo;  // the text without the leading "Goggles USB network: ", in the states in which it has it

    bool pode_configurar() const { return estado == A_CONFIGURAR; }
    bool operator==(const RedeUsb& o) const {
        return estado == o.estado && indice == o.indice && configurada == o.configurada && texto == o.texto;
    }
    bool operator!=(const RedeUsb& o) const { return !(*this == o); }
};

// How the goggles USB network is, from the IPv4 adapters of the PC and from the USB device. Separate from
// reading the system, for the self-test.
inline RedeUsb avaliar_rede_usb(const std::vector<AdaptadorIPv4>& adaptadores, DispositivoUsb usb = {}) {
    RedeUsb r;
    auto explicar = [&r](const std::string& motivo) {
        r.motivo = motivo;
        r.texto = formatar(tr("Goggles USB network: %s"), motivo.c_str());
    };
    const std::string fixo = std::string(PC_NA_REDE_USB) + "/" + std::to_string(PREFIXO_REDE_USB);
    const auto a = std::find_if(adaptadores.begin(), adaptadores.end(), [](const AdaptadorIPv4& x) { return x.oculos; });
    if (usb.problema) {
        r.estado = RedeUsb::SEM_REDE;
        explicar(formatar(tr("Windows did not activate the device (code %d); unplug the cable and plug it back in"), usb.problema));
        return r;
    }
    if (a == adaptadores.end()) {
        if (usb.presente) r.estado = RedeUsb::SEM_REDE;
        explicar(usb.presente ? tr("the goggles are on USB, but Windows has not shown their network yet")
                              : tr("the goggles are not connected to the PC over USB"));
        return r;
    }
    r.indice = a->indice;
    const std::string nome = utf8(a->nome);
    const EnderecoIPv4* nosso = nullptr;
    std::string outros;
    bool de_outro = false;  // a fixed address that neither this app nor VisorSim sets
    for (const EnderecoIPv4& e : a->enderecos) {
        if (e.ip == PC_NA_REDE_USB && e.prefixo == PREFIXO_REDE_USB)
            nosso = &e;
        else if (e.ip.rfind("169.254.", 0) != 0) {  // the link-local one that Windows sets by itself
            const std::string este = e.ip + "/" + std::to_string(e.prefixo);
            outros = outros.empty() ? este : formatar(tr("%s and %s"), outros.c_str(), este.c_str());  // i18n: joins two network addresses
            if (e.ip != PC_NA_REDE_USB && !a->dhcp) de_outro = true;
        }
    }
    r.configurada = nosso && !a->dhcp;
    for (const AdaptadorIPv4& x : adaptadores) {
        if (&x == &*a) continue;
        for (const EnderecoIPv4& e : x.enderecos) {
            if (e.ip != PC_NA_REDE_USB && e.ip != OCULOS) continue;
            r.estado = RedeUsb::CONFLITO;
            // i18n: an address, and two network adapters
            r.texto = formatar(tr("Goggles USB network conflict: %s is already on %s, and not only on %s"), e.ip.c_str(), utf8(x.nome).c_str(),
                               nome.c_str());
            return r;
        }
    }
    if (nosso && nosso->dad == EnderecoIPv4::DUPLICADO) {
        r.estado = RedeUsb::CONFLITO;
        // i18n: a network adapter, and an address
        r.texto = formatar(tr("Goggles USB network conflict: another device on the cable of %s already uses %s"), nome.c_str(), PC_NA_REDE_USB);
    } else if (nosso && nosso->dad == EnderecoIPv4::CONFERINDO) {
        r.estado = RedeUsb::CONFERINDO;
        explicar(formatar(tr("Windows is checking the address %s of %s"), fixo.c_str(), nome.c_str()));  // i18n: the second is a network adapter
    } else if (nosso) {
        r.estado = RedeUsb::PRONTA;
        // i18n: a network adapter, and its address
        r.texto = formatar(tr("Goggles USB network ready: %s at %s"), nome.c_str(), fixo.c_str());
    } else if (de_outro) {
        r.estado = RedeUsb::CONFLITO;
        // i18n: an address, and a network adapter
        r.texto = formatar(tr("Goggles USB network conflict: someone set the fixed address %s on %s, and this app leaves it alone"), outros.c_str(),
                           nome.c_str());
    } else {
        r.estado = RedeUsb::A_CONFIGURAR;
        // i18n: a network adapter, and the addresses it has and should have
        r.texto = !outros.empty() ? formatar(tr("Goggles USB network needs setup: %s is at %s, not at %s"), nome.c_str(), outros.c_str(), fixo.c_str())
                  : a->dhcp       ? formatar(tr("Goggles USB network needs setup: %s is on automatic, not at %s"), nome.c_str(), fixo.c_str())
                                  : formatar(tr("Goggles USB network needs setup: %s has no address, and should be at %s"), nome.c_str(), fixo.c_str());
    }
    return r;
}

// The adapter is known to be the goggles' by the USB device, and not by the name, which the user can change.
inline bool adaptador_dos_oculos(const char* guid) {
    const std::wstring chave = L"SYSTEM\\CurrentControlSet\\Control\\Network\\{4D36E972-E325-11CE-BFC1-08002BE10318}\\" +
                               larga(guid) + L"\\Connection";
    wchar_t pnp[512] = {};
    DWORD tam = sizeof pnp;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, chave.c_str(), L"PnPInstanceId", RRF_RT_REG_SZ, nullptr, pnp, &tam) != ERROR_SUCCESS)
        return false;
    const size_t n = wcslen(PNP_OCULOS);
    return _wcsnicmp(pnp, PNP_OCULOS, n) == 0 && (pnp[n] == L'&' || pnp[n] == L'\\');
}

// Only asked when the goggles network does not show up: with it up, another interface of theirs without a
// driver is not missed, and is not a problem.
inline DispositivoUsb dispositivo_dos_oculos() {
    DispositivoUsb d;
    const ULONG filtro = CM_GETIDLIST_FILTER_ENUMERATOR | CM_GETIDLIST_FILTER_PRESENT;
    ULONG n = 0;
    if (CM_Get_Device_ID_List_SizeW(&n, L"USB", filtro) != CR_SUCCESS || !n) return d;
    std::vector<wchar_t> ids(n + 1);
    if (CM_Get_Device_ID_ListW(L"USB", ids.data(), n, filtro) != CR_SUCCESS) return d;
    const size_t prefixo = wcslen(PNP_OCULOS);
    for (const wchar_t* id = ids.data(); *id; id += wcslen(id) + 1) {
        if (_wcsnicmp(id, PNP_OCULOS, prefixo) != 0 || (id[prefixo] != L'&' && id[prefixo] != L'\\')) continue;
        d.presente = true;
        DEVINST no = 0;
        ULONG estado = 0, problema = 0;
        if (CM_Locate_DevNodeW(&no, (DEVINSTID_W)id, CM_LOCATE_DEVNODE_NORMAL) == CR_SUCCESS &&
            CM_Get_DevNode_Status(&estado, &problema, no, 0) == CR_SUCCESS && (estado & DN_HAS_PROBLEM) && !d.problema)
            d.problema = (int)problema;
    }
    return d;
}

inline std::vector<AdaptadorIPv4> adaptadores_ipv4() {
    std::vector<AdaptadorIPv4> lista;
    std::vector<uint8_t> buf;
    ULONG tam = 32 * 1024, rc = ERROR_BUFFER_OVERFLOW;
    for (int i = 0; i < 3 && rc == ERROR_BUFFER_OVERFLOW; i++) {
        buf.resize(tam);
        rc = GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, nullptr,
                                  (IP_ADAPTER_ADDRESSES*)buf.data(), &tam);
    }
    if (rc != NO_ERROR) return lista;
    for (const IP_ADAPTER_ADDRESSES* p = (const IP_ADAPTER_ADDRESSES*)buf.data(); p; p = p->Next) {
        AdaptadorIPv4 a;
        a.nome = p->FriendlyName;
        a.indice = (int)p->IfIndex;
        a.oculos = adaptador_dos_oculos(p->AdapterName);
        a.dhcp = p->Dhcpv4Enabled != 0;
        for (const IP_ADAPTER_UNICAST_ADDRESS* u = p->FirstUnicastAddress; u; u = u->Next) {
            if (u->Address.lpSockaddr->sa_family != AF_INET) continue;
            char ip[INET_ADDRSTRLEN] = {};
            inet_ntop(AF_INET, &((const sockaddr_in*)u->Address.lpSockaddr)->sin_addr, ip, sizeof ip);
            a.enderecos.push_back({ip, u->OnLinkPrefixLength,
                                   u->DadState == IpDadStatePreferred   ? EnderecoIPv4::PRONTO
                                   : u->DadState == IpDadStateDuplicate ? EnderecoIPv4::DUPLICADO
                                                                        : EnderecoIPv4::CONFERINDO});
        }
        lista.push_back(std::move(a));
    }
    return lista;
}

inline RedeUsb rede_usb() {
    const std::vector<AdaptadorIPv4> lista = adaptadores_ipv4();
    const bool com_rede = std::any_of(lista.begin(), lista.end(), [](const AdaptadorIPv4& a) { return a.oculos; });
    return avaliar_rede_usb(lista, com_rede ? DispositivoUsb{true, 0} : dispositivo_dos_oculos());
}

// Sets 192.168.60.1/30 on the goggles adapter (configurar) or returns it to automatic, through Windows
// netsh as administrator: Windows asks for the permission through UAC, which shows the command line.
// Waits for netsh, and returns empty if it worked, or the error.
inline std::string rede_usb_mudar(int indice, bool configurar, HWND dono = nullptr) {
    wchar_t sistema[MAX_PATH] = {};
    GetSystemDirectoryW(sistema, MAX_PATH);
    const std::wstring netsh = std::wstring(sistema) + L"\\netsh.exe";
    std::wstring args = L"interface ipv4 set address name=" + std::to_wstring(indice);
    args += configurar ? L" source=static address=" + larga(PC_NA_REDE_USB) + L" mask=" + larga(MASCARA_REDE_USB) + L" gateway=none"
                       : L" source=dhcp";
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    SHELLEXECUTEINFOW s = {sizeof s};
    s.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    s.hwnd = dono;
    s.lpVerb = L"runas";
    s.lpFile = netsh.c_str();
    s.lpParameters = args.c_str();
    s.nShow = SW_HIDE;
    const BOOL abriu = ShellExecuteExW(&s);
    const DWORD falha = abriu ? 0 : GetLastError();
    if (SUCCEEDED(com)) CoUninitialize();
    if (!abriu)
        return falha == ERROR_CANCELLED ? tr("the Windows permission was declined, and the network did not change")
                                        : formatar(tr("Windows netsh did not open (error %lu), and the network did not change"), falha);
    DWORD saida = 1;
    if (s.hProcess) {
        WaitForSingleObject(s.hProcess, 30000);
        GetExitCodeProcess(s.hProcess, &saida);
        CloseHandle(s.hProcess);
    }
    return saida == 0 ? "" : formatar(tr("Windows netsh did not change the goggles adapter (exit code %lu)"), saida);
}
