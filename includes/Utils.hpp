#ifndef UTILS_HPP
#define UTILS_HPP

#include <sstream>
#include <string>

namespace Utils {
	template <typename T>
	std::string	toString(const T &value) {
		std::ostringstream	stream;

		stream << value;
		return stream.str();
	}

	std::string	toLower(std::string text);
	std::string	trim(const std::string &text);
	bool		endsWith(const std::string &text, const std::string &ending);

	// Returns -1 when the text is not a number or when it is too large
	long	parseUnsigned(const std::string &text, int base = 10);

	// Joins two parts of a path with exactly one slash
	std::string	joinPath(const std::string &left, const std::string &right);

	void		setNonBlocking(int fd);
}

#endif
