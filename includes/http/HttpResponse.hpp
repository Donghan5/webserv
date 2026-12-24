#ifndef HTTPRESPONSE_HPP
#define HTTPRESPONSE_HPP

#include <string>
#include <utility>
#include <vector>

class HttpResponse {
	private:
		int												_status;
		std::vector<std::pair<std::string, std::string> >	_headers;
		std::string										_body;

	public:
		HttpResponse(int status);
		HttpResponse(int status, const std::string &contentType, const std::string &body);
		~HttpResponse();

		// Builds the response from the headers and the body that a CGI script wrote
		static HttpResponse	fromCgiOutput(const std::string &output);

		void		addHeader(const std::string &name, const std::string &value);
		int			getStatus(void) const;
		std::string	toString(void) const;

		static std::string	getReason(int status);
};

#endif
