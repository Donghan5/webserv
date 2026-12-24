#include "http/HttpResponse.hpp"
#include "http/HttpError.hpp"
#include "Utils.hpp"
#include <sstream>

HttpResponse::HttpResponse(int status): _status(status) {}

HttpResponse::HttpResponse(int status, const std::string &contentType, const std::string &body):
	_status(status), _body(body) {
	this->addHeader("Content-Type", contentType);
}

HttpResponse::~HttpResponse() {}

void	HttpResponse::addHeader(const std::string &name, const std::string &value) {
	this->_headers.push_back(std::make_pair(name, value));
}

int	HttpResponse::getStatus(void) const {
	return this->_status;
}

/*
	A script writes headers, an empty line and the body. The lines can end with
	\n or \r\n. "Status: 404 Not Found" sets the status of the response.
*/
HttpResponse	HttpResponse::fromCgiOutput(const std::string &output) {
	std::istringstream	lines(output);
	std::string			line;
	HttpResponse		response(200);
	bool				hasStatus = false;

	while (std::getline(lines, line) && !Utils::trim(line).empty()) {
		const size_t		colon = line.find(':');
		const std::string	name = line.substr(0, colon);
		const std::string	lowerName = Utils::toLower(name);

		if (colon == std::string::npos)
			throw HttpError(502);

		const std::string	value = Utils::trim(line.substr(colon + 1));

		if (lowerName == "status") {
			response._status = static_cast<int>(Utils::parseUnsigned(value.substr(0, 3)));
			hasStatus = true;
			if (response._status < 200 || response._status > 599)
				throw HttpError(502);
		}
		else if (lowerName != "content-length" && lowerName != "connection")
			response.addHeader(name, value);
		if (lowerName == "location" && !hasStatus)
			response._status = 302;
	}
	if (!lines || (response._headers.empty() && !hasStatus))
		throw HttpError(502);
	response._body = output.substr(lines.tellg());
	return response;
}

std::string	HttpResponse::toString(void) const {
	std::ostringstream	text;

	text << "HTTP/1.1 " << this->_status << " " << getReason(this->_status) << "\r\n";
	for (size_t i = 0; i < this->_headers.size(); i++)
		text << this->_headers[i].first << ": " << this->_headers[i].second << "\r\n";
	if (this->_status != 204)
		text << "Content-Length: " << this->_body.length() << "\r\n";
	text << "Connection: close\r\n\r\n" << this->_body;
	return text.str();
}

std::string	HttpResponse::getReason(int status) {
	switch (status) {
		case 200: return "OK";
		case 201: return "Created";
		case 204: return "No Content";
		case 301: return "Moved Permanently";
		case 302: return "Found";
		case 303: return "See Other";
		case 304: return "Not Modified";
		case 307: return "Temporary Redirect";
		case 308: return "Permanent Redirect";
		case 400: return "Bad Request";
		case 401: return "Unauthorized";
		case 403: return "Forbidden";
		case 404: return "Not Found";
		case 405: return "Method Not Allowed";
		case 408: return "Request Timeout";
		case 413: return "Payload Too Large";
		case 431: return "Request Header Fields Too Large";
		case 500: return "Internal Server Error";
		case 501: return "Not Implemented";
		case 502: return "Bad Gateway";
		case 503: return "Service Unavailable";
		case 504: return "Gateway Timeout";
		case 505: return "HTTP Version Not Supported";
		default: return "Unknown";
	}
}
