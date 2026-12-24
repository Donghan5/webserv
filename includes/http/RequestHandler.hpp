#ifndef REQUESTHANDLER_HPP
#define REQUESTHANDLER_HPP

#include "config/Config.hpp"
#include "http/HttpRequest.hpp"
#include "http/HttpResponse.hpp"
#include <map>
#include <string>

/*
	Answers one request with the settings of its location: redirects, static
	files, directory listings, uploads and deletions.
	Every problem is reported with an HttpError.
*/
class RequestHandler {
	private:
		const HttpRequest		&_request;
		const LocationConfig	&_location;
		std::string				_filePath;	// the file or directory on the disk

		RequestHandler(const RequestHandler &rightSide);
		RequestHandler	&operator=(const RequestHandler &rightSide);

		std::string		findFilePath(void) const;
		std::string		findIndexFile(void) const;
		HttpResponse	serveFile(const std::string &path) const;
		HttpResponse	serveDirectory(void) const;
		HttpResponse	listDirectory(void) const;
		HttpResponse	storeFile(void) const;
		HttpResponse	deleteFile(void) const;

	public:
		typedef std::map<std::string, std::string>	Environment;

		RequestHandler(const HttpRequest &request, const LocationConfig &location);
		~RequestHandler();

		bool			isRedirected(void) const;
		HttpResponse	redirect(void) const;
		bool			isMethodAllowed(void) const;
		HttpResponse	handle(void) const;

		// Scripts are not handled here, but by a CgiProcess
		bool				isScript(void) const;
		const std::string	&getFilePath(void) const;
		Environment			getScriptEnvironment(int port) const;

		static HttpResponse	makeError(int status, const Settings &settings);
};

#endif
