#include "http/RequestHandler.hpp"
#include "http/CgiProcess.hpp"
#include "http/HttpError.hpp"
#include "http/MimeTypes.hpp"
#include "http/Url.hpp"
#include "Utils.hpp"
#include <cctype>
#include <cstdio>
#include <ctime>
#include <dirent.h>
#include <fstream>
#include <set>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

static bool	exists(const std::string &path) {
	return access(path.c_str(), F_OK) == 0;
}

static bool	isDirectory(const std::string &path) {
	struct stat	info;

	return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}

static bool	isRegularFile(const std::string &path) {
	struct stat	info;

	return stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode);
}

static bool	readFile(const std::string &path, std::string &content) {
	std::ifstream		file(path.c_str(), std::ios::binary);
	std::ostringstream	stream;

	if (!isRegularFile(path) || !file)
		return false;
	stream << file.rdbuf();
	content = stream.str();
	return true;
}

RequestHandler::RequestHandler(const HttpRequest &request, const LocationConfig &location):
	_request(request), _location(location), _filePath(this->findFilePath()) {}

RequestHandler::~RequestHandler() {}

/*
	root is put in front of the whole path of the request, alias replaces the
	part that belongs to the location.
*/
std::string	RequestHandler::findFilePath(void) const {
	const std::string	&path = this->_request.path;

	if (this->_location.alias.empty())
		return Utils::joinPath(this->_location.root, path);
	if (path.length() <= this->_location.path.length())
		return this->_location.alias;
	return Utils::joinPath(this->_location.alias, path.substr(this->_location.path.length()));
}

const std::string	&RequestHandler::getFilePath(void) const {
	return this->_filePath;
}

bool	RequestHandler::isRedirected(void) const {
	return !this->_location.redirectUrl.empty();
}

HttpResponse	RequestHandler::redirect(void) const {
	HttpResponse	response(this->_location.redirectStatus, "text/plain", "Redirect");

	response.addHeader("Location", this->_location.redirectUrl);
	return response;
}

bool	RequestHandler::isMethodAllowed(void) const {
	return this->_location.allowedMethods.count(this->_request.method) == 1;
}

HttpResponse	RequestHandler::handle(void) const {
	if (this->_request.method == "POST")
		return this->storeFile();
	if (!exists(this->_filePath))
		throw HttpError(404);
	if (this->_request.method == "DELETE")
		return this->deleteFile();
	if (isDirectory(this->_filePath))
		return this->serveDirectory();
	return this->serveFile(this->_filePath);
}

HttpResponse	RequestHandler::serveFile(const std::string &path) const {
	std::string	content;

	if (!readFile(path, content))
		throw HttpError(403);
	return HttpResponse(200, MimeTypes::find(path), content);
}

/*
	The path of a directory has to end with a slash, otherwise the relative links
	of its page would point to the wrong place.
*/
HttpResponse	RequestHandler::serveDirectory(void) const {
	const std::string	&path = this->_request.path;

	if (path[path.length() - 1] != '/') {
		HttpResponse	response(301, "text/plain", "Redirect");

		response.addHeader("Location", Url::encode(path) + "/");
		return response;
	}

	const std::string	indexFile = this->findIndexFile();

	if (!indexFile.empty())
		return this->serveFile(indexFile);
	if (!this->_location.autoindex)
		throw HttpError(403);
	return this->listDirectory();
}

/*
	Returns an empty string when the directory has no index file.
*/
std::string	RequestHandler::findIndexFile(void) const {
	for (size_t i = 0; i < this->_location.index.size(); i++) {
		const std::string	path = Utils::joinPath(this->_filePath, this->_location.index[i]);

		if (isRegularFile(path))
			return path;
	}
	return "";
}

static std::string	escapeHtml(const std::string &text) {
	std::string	escaped;

	for (size_t i = 0; i < text.length(); i++) {
		switch (text[i]) {
			case '&': escaped += "&amp;"; break ;
			case '<': escaped += "&lt;"; break ;
			case '>': escaped += "&gt;"; break ;
			case '"': escaped += "&quot;"; break ;
			default: escaped += text[i];
		}
	}
	return escaped;
}

HttpResponse	RequestHandler::listDirectory(void) const {
	const std::string		title = "Index of " + escapeHtml(this->_request.path);
	std::ostringstream		html;
	std::set<std::string>	names;
	DIR						*directory = opendir(this->_filePath.c_str());

	if (directory == NULL)
		throw HttpError(403);
	for (const dirent *entry = readdir(directory); entry != NULL; entry = readdir(directory)) {
		if (std::string(entry->d_name) != ".")
			names.insert(entry->d_name);
	}
	closedir(directory);

	html << "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>" << title
		<< "</title></head><body>\n<h1>" << title << "</h1><hr><table>\n"
		<< "<tr><th>Name</th><th>Size</th><th>Last Modified</th></tr>\n";
	for (std::set<std::string>::const_iterator it = names.begin(); it != names.end(); ++it) {
		struct stat	info;
		char		date[32];

		if (stat(Utils::joinPath(this->_filePath, *it).c_str(), &info) != 0)
			continue ;
		std::strftime(date, sizeof(date), "%d-%m-%Y %H:%M", std::localtime(&info.st_mtime));

		const std::string	name = S_ISDIR(info.st_mode) ? *it + "/" : *it;

		html << "<tr><td><a href=\"" << Url::encode(this->_request.path + name) << "\">"
			<< escapeHtml(name) << "</a></td><td>" << info.st_size << "</td><td>"
			<< date << "</td></tr>\n";
	}
	html << "</table><hr></body></html>\n";
	return HttpResponse(200, "text/html; charset=utf-8", html.str());
}

/*
	The body of the request becomes the content of the file. With upload_store,
	only the name of the file is taken from the path.
*/
HttpResponse	RequestHandler::storeFile(void) const {
	const std::string	name = this->_request.path.substr(this->_request.path.rfind('/') + 1);
	const std::string	path = this->_location.uploadStore.empty()
		? this->_filePath : Utils::joinPath(this->_location.uploadStore, name);
	const bool			isNew = !exists(path);

	if (name.empty() || (!isNew && !isRegularFile(path)))
		throw HttpError(403);

	std::ofstream	file(path.c_str(), std::ios::binary);

	if (!file)
		throw HttpError(exists(path.substr(0, path.rfind('/') + 1)) ? 403 : 404);
	file << this->_request.body;
	file.close();
	if (!file)
		throw HttpError(500);
	return isNew ? HttpResponse(201, "text/plain", "Created")
		: HttpResponse(200, "text/plain", "OK - File Updated");
}

HttpResponse	RequestHandler::deleteFile(void) const {
	if (!isRegularFile(this->_filePath) || std::remove(this->_filePath.c_str()) != 0)
		throw HttpError(403);
	return HttpResponse(204);
}

bool	RequestHandler::isScript(void) const {
	return !CgiProcess::findInterpreter(this->_filePath).empty();
}

RequestHandler::Environment	RequestHandler::getScriptEnvironment(int port) const {
	const HttpRequest	&request = this->_request;
	Environment			environment;

	// Every header is passed on: "User-Agent: x" becomes HTTP_USER_AGENT=x
	for (HttpRequest::Headers::const_iterator it = request.headers.begin();
		it != request.headers.end(); ++it) {
		std::string	name = "HTTP_";

		for (size_t i = 0; i < it->first.length(); i++)
			name += it->first[i] == '-' ? '_' : std::toupper(it->first[i]);
		// A "Proxy" header must not set the proxy of the script (httpoxy)
		if (name != "HTTP_PROXY")
			environment[name] = it->second;
	}
	environment["GATEWAY_INTERFACE"] = "CGI/1.1";
	environment["SERVER_SOFTWARE"] = "webserv";
	environment["SERVER_PROTOCOL"] = request.version;
	environment["SERVER_NAME"] = request.getHostName();
	environment["SERVER_PORT"] = Utils::toString(port);
	environment["REQUEST_METHOD"] = request.method;
	environment["SCRIPT_NAME"] = request.path;
	environment["SCRIPT_FILENAME"] = this->_filePath;
	environment["PATH_INFO"] = request.path;
	environment["QUERY_STRING"] = request.query;
	environment["CONTENT_TYPE"] = request.getHeader("content-type");
	environment["CONTENT_LENGTH"] = Utils::toString(request.body.length());
	environment["UPLOAD_STORE"] = this->_location.uploadStore;
	return environment;
}

/*
	Uses the configured error page, or a line of text when there is none.
*/
HttpResponse	RequestHandler::makeError(int status, const Settings &settings) {
	const std::map<int, std::string>::const_iterator	page = settings.errorPages.find(status);
	std::string											content;

	if (page != settings.errorPages.end() && readFile(page->second, content))
		return HttpResponse(status, MimeTypes::find(page->second), content);
	return HttpResponse(status, "text/plain", HttpResponse::getReason(status) + "\n");
}
