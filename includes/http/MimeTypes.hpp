#ifndef MIMETYPES_HPP
#define MIMETYPES_HPP

#include <string>

namespace MimeTypes {
	// Chooses the Content-Type by the ending of the file name
	std::string	find(const std::string &path);
}

#endif
