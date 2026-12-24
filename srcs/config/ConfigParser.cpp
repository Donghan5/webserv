#include "config/ConfigParser.hpp"
#include "Logger.hpp"
#include "Utils.hpp"
#include <climits>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>

ConfigParser::ConfigParser(const std::string &path): _position(0) {
	std::ifstream		file(path.c_str());
	std::stringstream	content;

	if (!file)
		throw std::runtime_error("could not open " + path);
	content << file.rdbuf();
	this->tokenize(content.str());
}

ConfigParser::~ConfigParser() {}

/*
	A # starts a comment that ends with the line.
*/
void	ConfigParser::tokenize(const std::string &text) {
	std::istringstream	lines(text);
	std::string			line;

	for (int number = 1; std::getline(lines, line); number++) {
		std::string	spaced;

		line = line.substr(0, line.find('#'));
		for (size_t i = 0; i < line.length(); i++) {
			if (line[i] == '{' || line[i] == '}' || line[i] == ';')
				spaced += std::string(" ") + line[i] + " ";
			else
				spaced += line[i];
		}
		std::istringstream	words(spaced);
		Token				token;
		token.line = number;
		while (words >> token.text)
			this->_tokens.push_back(token);
	}
}

void	ConfigParser::fail(const std::string &message) const {
	const int	line = this->_position > 0 ? this->_tokens[this->_position - 1].line : 1;

	throw std::runtime_error("line " + Utils::toString(line) + ": " + message);
}

/*
	Returns an empty string at the end of the file.
*/
std::string	ConfigParser::peek(void) const {
	if (this->_position == this->_tokens.size())
		return "";
	return this->_tokens[this->_position].text;
}

std::string	ConfigParser::next(void) {
	if (this->_position == this->_tokens.size())
		this->fail("unexpected end of file, is a } missing?");
	return this->_tokens[this->_position++].text;
}

void	ConfigParser::expect(const std::string &text) {
	const std::string	token = this->next();

	if (token != text)
		this->fail("expected " + text + " instead of " + token);
}

/*
	Reads "name value... ;" and returns the words without the semicolon.
*/
ConfigParser::Words	ConfigParser::readDirective(void) {
	Words		words;
	std::string	word = this->next();

	while (word != ";") {
		if (word == "{" || word == "}")
			this->fail("a ; is missing before " + word);
		words.push_back(word);
		word = this->next();
	}
	if (words.size() < 2)
		this->fail("a directive needs a name and a value");
	return words;
}

HttpConfig	ConfigParser::parse(void) {
	HttpConfig	http;

	this->expect("http");
	this->expect("{");
	while (this->peek() != "}") {
		if (this->peek() == "server")
			this->parseServer(http);
		else
			this->setHttpDirective(http, this->readDirective());
	}
	this->expect("}");
	if (!this->peek().empty())
		this->fail("unexpected text after the http block: " + this->peek());
	this->checkServers(http);
	return http;
}

void	ConfigParser::parseServer(HttpConfig &http) {
	ServerConfig	server;

	this->expect("server");
	this->expect("{");
	while (this->peek() != "}") {
		if (this->peek() == "location")
			this->parseLocation(server.locations);
		else
			this->setServerDirective(server, this->readDirective());
	}
	this->expect("}");
	http.servers.push_back(server);
}

/*
	Locations inside a location are added to the same list, because their paths
	are complete ones. Only their missing settings come from the outer location.
*/
void	ConfigParser::parseLocation(std::vector<LocationConfig> &locations) {
	LocationConfig				location;
	std::vector<LocationConfig>	inner;

	this->expect("location");
	location.path = this->next();
	if (location.path[0] != '/')
		this->fail("the path of a location has to start with /");
	this->expect("{");
	while (this->peek() != "}") {
		if (this->peek() == "location")
			this->parseLocation(inner);
		else
			this->setLocationDirective(location, this->readDirective());
	}
	this->expect("}");
	this->addLocation(locations, location);
	for (size_t i = 0; i < inner.size(); i++) {
		inner[i].inheritFromLocation(location);
		this->addLocation(locations, inner[i]);
	}
}

void	ConfigParser::addLocation(std::vector<LocationConfig> &locations, const LocationConfig &location) {
	for (size_t i = 0; i < locations.size(); i++) {
		if (locations[i].path == location.path)
			this->fail("duplicate location " + location.path);
	}
	locations.push_back(location);
}

/*
	Handles the directives that are allowed in every block.
	Returns false when it is another one.
*/
bool	ConfigParser::setSharedDirective(Settings &settings, const Words &words) {
	const std::string	&name = words[0];

	if (name == "root")
		settings.root = words[1];
	else if (name == "index")
		settings.index.assign(words.begin() + 1, words.end());
	else if (name == "client_max_body_size") {
		settings.hasMaxBodySize = true;
		settings.maxBodySize = this->parseSize(words[1]);
	}
	else if (name == "error_page") {
		if (words.size() < 3)
			this->fail("error_page needs a status and a file");
		for (size_t i = 1; i < words.size() - 1; i++)
			settings.errorPages[this->parseNumber(words[i], 400, 599)] = words.back();
	}
	else if (name == "add_header" || name == "keepalive_timeout" || name == "proxy_pass")
		Logger::log(Logger::WARNING, name + " is not supported and has no effect");
	else
		return false;
	return true;
}

void	ConfigParser::setHttpDirective(HttpConfig &http, const Words &words) {
	if (!this->setSharedDirective(http, words))
		this->fail("unknown directive in http: " + words[0]);
}

/*
	return [status] url;
*/
static bool	isRedirect(const std::vector<std::string> &words) {
	return words[0] == "return" && words.size() <= 3;
}

void	ConfigParser::setServerDirective(ServerConfig &server, const Words &words) {
	if (words[0] == "listen") {
		const size_t	colon = words[1].find(':');

		if (colon != std::string::npos)
			server.host = words[1].substr(0, colon);
		server.port = this->parseNumber(
			colon == std::string::npos ? words[1] : words[1].substr(colon + 1), 1, 65535);
	}
	else if (words[0] == "server_name") {
		for (size_t i = 1; i < words.size(); i++)
			server.names.push_back(Utils::toLower(words[i]));
	}
	else if (isRedirect(words)) {
		server.redirectStatus = words.size() == 3 ? this->parseNumber(words[1], 300, 399) : 301;
		server.redirectUrl = words.back();
	}
	else if (!this->setSharedDirective(server, words))
		this->fail("unknown directive in server: " + words[0]);
}

void	ConfigParser::setLocationDirective(LocationConfig &location, const Words &words) {
	if (words[0] == "alias")
		location.alias = words[1];
	else if (words[0] == "upload_store")
		location.uploadStore = words[1];
	else if (words[0] == "autoindex") {
		if (words[1] != "on" && words[1] != "off")
			this->fail("autoindex has to be on or off");
		location.autoindex = words[1] == "on";
	}
	else if (words[0] == "allowed_methods") {
		for (size_t i = 1; i < words.size(); i++) {
			if (words[i] != "GET" && words[i] != "POST" && words[i] != "DELETE")
				this->fail("unsupported method " + words[i]);
			location.allowedMethods.insert(words[i]);
		}
	}
	else if (isRedirect(words)) {
		location.redirectStatus = words.size() == 3 ? this->parseNumber(words[1], 300, 399) : 301;
		location.redirectUrl = words.back();
	}
	else if (!this->setSharedDirective(location, words))
		this->fail("unknown directive in location: " + words[0]);
}

/*
	Called at the end, when all directives are known: the ones after an inner
	block count for it too.
*/
void	ConfigParser::checkServers(HttpConfig &http) const {
	if (http.servers.empty())
		throw std::runtime_error("no server block found");
	if (http.servers.size() == 1 && http.servers[0].port == 0)
		http.servers[0].port = 80;
	for (size_t i = 0; i < http.servers.size(); i++) {
		ServerConfig	&server = http.servers[i];

		if (server.port == 0)
			throw std::runtime_error("a server has no listen directive");
		if (server.locations.empty())
			throw std::runtime_error("a server has no location block");
		server.inheritFrom(http);
		for (size_t k = 0; k < server.locations.size(); k++)
			server.locations[k].inheritFrom(server);
	}
}

int	ConfigParser::parseNumber(const std::string &text, int min, int max) const {
	const long	number = Utils::parseUnsigned(text);

	if (number < min || number > max)
		this->fail("invalid number " + text);
	return static_cast<int>(number);
}

/*
	A number of bytes, or of thousands (K), millions (M) or billions (G) of bytes.
	0 turns the limit off.
*/
long	ConfigParser::parseSize(const std::string &text) const {
	const std::string	units = "bkmg";
	const size_t		unit = units.find(Utils::toLower(text.substr(text.length() - 1)));
	long			size;

	size = Utils::parseUnsigned(unit == std::string::npos ? text : text.substr(0, text.length() - 1));
	for (size_t i = 0; unit != std::string::npos && i < unit && size >= 0; i++)
		size = size > LONG_MAX / 1000 ? -1 : size * 1000;
	if (size < 0)
		this->fail("invalid size " + text);
	return size == 0 ? Settings::UNLIMITED : size;
}
