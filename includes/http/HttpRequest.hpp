#ifndef HTTPREQUEST_HPP
#define HTTPREQUEST_HPP

#include <map>
#include <string>

struct HttpRequest {
	typedef std::map<std::string, std::string>	Headers;

	std::string	method;
	std::string	path;		// decoded, without query, never leaves the root
	std::string	query;		// as it was sent, without the question mark
	std::string	version;
	Headers		headers;	// the names are in lower case
	std::string	body;

	// Returns an empty string when the header is missing
	std::string	getHeader(const std::string &name) const;
	std::string	getHostName(void) const;
};

#endif
