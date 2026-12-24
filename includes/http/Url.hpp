#ifndef URL_HPP
#define URL_HPP

#include <string>

namespace Url {
	// Both throw an HttpError if the path is invalid
	std::string	decode(const std::string &text);
	std::string	normalize(const std::string &path);

	std::string	encode(const std::string &path);
}

#endif
