#include "http/RequestParser.hpp"
#include "config/Config.hpp"
#include "http/HttpError.hpp"
#include "http/Url.hpp"
#include "Utils.hpp"
#include <algorithm>
#include <sstream>

RequestParser::RequestParser(): _state(HEAD), _maxBodySize(0), _missing(0) {}

RequestParser::~RequestParser() {}

bool	RequestParser::isHeadComplete(void) const {
	return this->_state == HEAD_COMPLETE;
}

bool	RequestParser::isComplete(void) const {
	return this->_state == COMPLETE;
}

const HttpRequest	&RequestParser::getRequest(void) const {
	return this->_request;
}

void	RequestParser::add(const char *data, size_t length) {
	this->_buffer.append(data, length);
	this->parse();
}

/*
	Continues after the head, see the class description.
*/
void	RequestParser::readBody(long maxBodySize) {
	const std::string	encoding = Utils::toLower(this->_request.getHeader("transfer-encoding"));
	const std::string	length = this->_request.getHeader("content-length");

	this->_maxBodySize = maxBodySize;
	if (!encoding.empty()) {
		if (!length.empty())
			throw HttpError(400);
		if (encoding != "chunked")
			throw HttpError(501);
		this->_state = CHUNK_SIZE;
	}
	else {
		const long	size = length.empty() ? 0 : Utils::parseUnsigned(length);

		if (size < 0)
			throw HttpError(400);
		this->_missing = size;
		this->checkBodySize(this->_missing);
		this->_state = BODY;
	}
	this->parse();
}

void	RequestParser::parse(void) {
	while (this->parseNext())
		;
}

/*
	Every step returns true if it finished and the next one can start, and false
	if it needs more data.
*/
bool	RequestParser::parseNext(void) {
	switch (this->_state) {
		case HEAD:
			return this->parseHead();
		case BODY:
			return this->parseBody();
		case CHUNK_SIZE:
			return this->parseChunkSize();
		case CHUNK_DATA:
			return this->parseChunkData();
		case TRAILER:
			return this->parseTrailer();
		default:
			return false;
	}
}

bool	RequestParser::parseHead(void) {
	const size_t	end = this->_buffer.find("\r\n\r\n");

	if (std::min(end, this->_buffer.length()) > MAX_HEAD_SIZE)
		throw HttpError(431);
	if (end == std::string::npos)
		return false;

	std::istringstream	head(this->_buffer.substr(0, end));
	std::string			line;

	std::getline(head, line);
	this->parseRequestLine(line);
	while (std::getline(head, line))
		this->parseHeader(line);
	if (this->_request.version == "HTTP/1.1" && this->_request.getHeader("host").empty())
		throw HttpError(400);
	this->_buffer.erase(0, end + 4);
	this->_state = HEAD_COMPLETE;
	return false;
}

/*
	GET /path?query HTTP/1.1
*/
void	RequestParser::parseRequestLine(const std::string &line) {
	std::istringstream	words(line);
	std::string			target;
	std::string			rest;

	if (!(words >> this->_request.method >> target >> this->_request.version) || words >> rest)
		throw HttpError(400);
	if (this->_request.version != "HTTP/1.1" && this->_request.version != "HTTP/1.0")
		throw HttpError(505);

	const size_t	queryStart = target.find('?');

	if (queryStart != std::string::npos)
		this->_request.query = target.substr(queryStart + 1);
	this->_request.path = Url::normalize(Url::decode(target.substr(0, queryStart)));
}

/*
	Name: value
*/
void	RequestParser::parseHeader(const std::string &line) {
	const size_t		colon = line.find(':');
	const std::string	name = Utils::toLower(line.substr(0, colon));

	if (colon == std::string::npos || name.empty()
		|| name.find_first_of(" \t\r") != std::string::npos)
		throw HttpError(400);

	const std::string	value = Utils::trim(line.substr(colon + 1));

	if (this->_request.headers.count(name) == 0)
		this->_request.headers[name] = value;
	else if (name == "host" || name == "content-length" || name == "transfer-encoding")
		throw HttpError(400);
	else
		this->_request.headers[name] += (name == "cookie" ? "; " : ", ") + value;
}

bool	RequestParser::parseBody(void) {
	const size_t	length = std::min(this->_missing, this->_buffer.length());

	this->_request.body.append(this->_buffer, 0, length);
	this->_buffer.erase(0, length);
	this->_missing -= length;
	if (this->_missing == 0)
		this->_state = COMPLETE;
	return false;
}

/*
	The size is hexadecimal and can be followed by extensions: "1f;name=value".
*/
bool	RequestParser::parseChunkSize(void) {
	std::string	line;

	if (!this->takeLine(line))
		return false;

	const long	size = Utils::parseUnsigned(Utils::trim(line.substr(0, line.find(';'))), 16);

	if (size < 0)
		throw HttpError(400);
	this->checkBodySize(size);
	this->_missing = size;
	this->_state = size == 0 ? TRAILER : CHUNK_DATA;
	return true;
}

bool	RequestParser::parseChunkData(void) {
	if (this->_buffer.length() < this->_missing + 2)
		return false;
	if (this->_buffer.compare(this->_missing, 2, "\r\n") != 0)
		throw HttpError(400);
	this->_request.body.append(this->_buffer, 0, this->_missing);
	this->_buffer.erase(0, this->_missing + 2);
	this->_state = CHUNK_SIZE;
	return true;
}

/*
	Headers after the last chunk are allowed and ignored. An empty line ends them.
*/
bool	RequestParser::parseTrailer(void) {
	std::string	line;

	if (!this->takeLine(line))
		return false;
	if (line.empty())
		this->_state = COMPLETE;
	return true;
}

bool	RequestParser::takeLine(std::string &line) {
	const size_t	end = this->_buffer.find("\r\n");

	if (std::min(end, this->_buffer.length()) > MAX_CHUNK_LINE)
		throw HttpError(400);
	if (end == std::string::npos)
		return false;
	line = this->_buffer.substr(0, end);
	this->_buffer.erase(0, end + 2);
	return true;
}

void	RequestParser::checkBodySize(size_t added) const {
	if (this->_maxBodySize == Settings::UNLIMITED)
		return ;

	const size_t	limit = static_cast<size_t>(this->_maxBodySize);

	if (added > limit || this->_request.body.length() > limit - added)
		throw HttpError(413);
}
