#ifndef CGIPROCESS_HPP
#define CGIPROCESS_HPP

#include <map>
#include <string>
#include <sys/types.h>

/*
	A running CGI script. The body of the request is written to its standard
	input, the response is read from its standard output. Both pipes are
	non-blocking, the event loop tells when they are ready.
*/
class CgiProcess {
	private:
		pid_t		_pid;
		int			_inputFd;
		int			_outputFd;
		std::string	_input;
		size_t		_written;
		std::string	_output;

		CgiProcess(const CgiProcess &rightSide);
		CgiProcess	&operator=(const CgiProcess &rightSide);

		static void	run(const std::string &interpreter, const std::string &scriptPath,
			const std::map<std::string, std::string> &environment);

	public:
		// Throws an HttpError if the script cannot be started
		CgiProcess(const std::string &scriptPath,
			const std::map<std::string, std::string> &environment, const std::string &input);
		~CgiProcess();

		// Returns an empty string if the file is not a script
		static std::string	findInterpreter(const std::string &path);

		int					getInputFd(void) const;
		int					getOutputFd(void) const;
		const std::string	&getOutput(void) const;

		// Both return false when there is nothing left to do
		bool	writeInput(void);
		bool	readOutput(void);
		void	closeInput(void);
};

#endif
