#include "http/MimeTypes.hpp"
#include "Utils.hpp"

struct MimeType {
	const char	*extension;
	const char	*name;
};

static const MimeType	g_types[] = {
	{".html", "text/html; charset=utf-8"},
	{".htm", "text/html; charset=utf-8"},
	{".css", "text/css; charset=utf-8"},
	{".js", "text/javascript; charset=utf-8"},
	{".json", "application/json; charset=utf-8"},
	{".txt", "text/plain; charset=utf-8"},
	{".xml", "application/xml"},
	{".pdf", "application/pdf"},
	{".zip", "application/zip"},
	{".png", "image/png"},
	{".jpg", "image/jpeg"},
	{".jpeg", "image/jpeg"},
	{".gif", "image/gif"},
	{".svg", "image/svg+xml"},
	{".ico", "image/x-icon"},
	{".webp", "image/webp"},
	{".mp3", "audio/mpeg"},
	{".mp4", "video/mp4"},
	{".webm", "video/webm"},
	{".woff2", "font/woff2"}
};

std::string	MimeTypes::find(const std::string &path) {
	const std::string	name = Utils::toLower(path);

	for (size_t i = 0; i < sizeof(g_types) / sizeof(*g_types); i++) {
		if (Utils::endsWith(name, g_types[i].extension))
			return g_types[i].name;
	}
	return "text/plain; charset=utf-8";
}
