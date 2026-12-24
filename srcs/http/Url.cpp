#include "http/Url.hpp"
#include "http/HttpError.hpp"
#include "Utils.hpp"
#include <cctype>
#include <sstream>
#include <vector>

/*
	"a%20b" gives "a b".
*/
std::string	Url::decode(const std::string &text) {
	std::string	decoded;

	for (size_t i = 0; i < text.length(); i++) {
		if (text[i] != '%') {
			decoded += text[i];
			continue ;
		}

		const long	code = Utils::parseUnsigned(text.substr(i + 1, 2), 16);

		if (i + 2 >= text.length() || code <= 0)
			throw HttpError(400);
		decoded += static_cast<char>(code);
		i += 2;
	}
	return decoded;
}

/*
	Resolves "." and "..", so that "/a/./b/../c/" gives "/a/c/".
	A path that would leave the root is refused.
*/
std::string	Url::normalize(const std::string &path) {
	std::istringstream			parts(path);
	std::string					part;
	std::vector<std::string>	kept;
	std::string					result;

	if (path.empty() || path[0] != '/')
		throw HttpError(400);
	while (std::getline(parts, part, '/')) {
		if (part == "..") {
			if (kept.empty())
				throw HttpError(400);
			kept.pop_back();
		}
		else if (!part.empty() && part != ".")
			kept.push_back(part);
	}
	for (size_t i = 0; i < kept.size(); i++)
		result += "/" + kept[i];

	const bool	isDirectory = path[path.length() - 1] == '/' || part == "." || part == "..";

	return isDirectory || result.empty() ? result + "/" : result;
}

std::string	Url::encode(const std::string &path) {
	const std::string	digits = "0123456789ABCDEF";
	const std::string	unchanged = "/-_.~";
	std::string			encoded;

	for (size_t i = 0; i < path.length(); i++) {
		const unsigned char	byte = path[i];

		if ((byte < 128 && std::isalnum(byte)) || unchanged.find(byte) != std::string::npos)
			encoded += byte;
		else
			encoded += std::string("%") + digits[byte / 16] + digits[byte % 16];
	}
	return encoded;
}
