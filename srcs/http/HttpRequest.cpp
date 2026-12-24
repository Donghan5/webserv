#include "http/HttpRequest.hpp"
#include "Utils.hpp"

std::string	HttpRequest::getHeader(const std::string &name) const {
	const Headers::const_iterator	header = this->headers.find(name);

	return header == this->headers.end() ? "" : header->second;
}

/*
	"localhost:8080" gives "localhost".
*/
std::string	HttpRequest::getHostName(void) const {
	const std::string	host = this->getHeader("host");

	return Utils::toLower(host.substr(0, host.find(':')));
}
