#include "Net.h"
#include "Log.h"

namespace fg {
	bool NetStartup() {
		static bool started = [] {
			WSADATA wsa;
			int err = WSAStartup(MAKEWORD(2, 2), &wsa);
			if (err) Log("WSAStartup failed: %d", err);
			return err == 0;
		}();
		return started;
	}

	UdpSocket::~UdpSocket() {
		Close();
	}

	bool UdpSocket::Open(uint16_t bindPort) {
		sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
		if (sock == INVALID_SOCKET) {
			Log("socket() failed: %d", WSAGetLastError());
			return false;
		}

		u_long nonBlocking = 1;
		ioctlsocket(sock, FIONBIO, &nonBlocking);

		// Without this, an ICMP "port unreachable" from a peer that closed its game makes every later recvfrom fail.
		BOOL reportReset = FALSE;
		DWORD bytes{};
		WSAIoctl(sock, _WSAIOW(IOC_VENDOR, 12) /* SIO_UDP_CONNRESET */, &reportReset, sizeof(reportReset), nullptr, 0, &bytes, nullptr, nullptr);

		sockaddr_in local{};
		local.sin_family = AF_INET;
		local.sin_addr.s_addr = htonl(INADDR_ANY);
		local.sin_port = htons(bindPort);
		if (bind(sock, reinterpret_cast<sockaddr*>(&local), sizeof(local)) == SOCKET_ERROR) {
			Log("bind() to UDP port %u failed: %d (is another copy of the game or another program using it?)", bindPort, WSAGetLastError());
			Close();
			return false;
		}
		return true;
	}

	void UdpSocket::Close() {
		if (sock != INVALID_SOCKET) {
			closesocket(sock);
			sock = INVALID_SOCKET;
		}
	}

	void UdpSocket::SendTo(const sockaddr_in& to, const void* data, int size) {
		if (sock == INVALID_SOCKET) return;
		sendto(sock, static_cast<const char*>(data), size, 0, reinterpret_cast<const sockaddr*>(&to), sizeof(to));
	}

	int UdpSocket::RecvFrom(sockaddr_in& from, void* buffer, int size) {
		if (sock == INVALID_SOCKET) return 0;
		int fromLen = sizeof(from);
		int n = recvfrom(sock, static_cast<char*>(buffer), size, 0, reinterpret_cast<sockaddr*>(&from), &fromLen);
		return n > 0 ? n : 0;
	}

	bool Resolve(const std::string& host, uint16_t port, sockaddr_in& out) {
		addrinfo hints{};
		hints.ai_family = AF_INET;
		hints.ai_socktype = SOCK_DGRAM;
		addrinfo* result{};
		if (getaddrinfo(host.c_str(), nullptr, &hints, &result) != 0 || !result) {
			Log("Could not resolve host address '%s'", host.c_str());
			return false;
		}
		out = *reinterpret_cast<sockaddr_in*>(result->ai_addr);
		out.sin_port = htons(port);
		freeaddrinfo(result);
		return true;
	}

	std::string AddrToString(const sockaddr_in& addr) {
		char ip[INET_ADDRSTRLEN]{};
		inet_ntop(AF_INET, &addr.sin_addr, ip, sizeof(ip));
		return std::string{ ip } + ":" + std::to_string(ntohs(addr.sin_port));
	}

	uint64_t AddrKey(const sockaddr_in& addr) {
		return (static_cast<uint64_t>(addr.sin_addr.s_addr) << 16) | addr.sin_port;
	}
}
