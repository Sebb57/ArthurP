#ifndef UCI_HPP_
#define UCI_HPP_

#include "protocol/AProtocol.hpp"
#include <string>
#include <thread>

namespace protocol {

class UCI final : public AProtocol {
    public:
        UCI();
        ~UCI() final;

        UCI(const UCI&) = delete;
        UCI& operator=(const UCI&) = delete;
        UCI(UCI&&) = delete;
        UCI& operator=(UCI&&) = delete;

    private:
        void debug(std::string& /*arg*/);
        static void setoption(std::string& /*args*/);
        void ucinewgame(std::string& /*unused*/);
        void position(std::string& /*args*/);
        void go(std::string& /*args*/);
        void stop(std::string& /*args*/);
        void quit(std::string& /*args*/);
        static void ponderhit(std::string& /*args*/);

        void waitForSearch();

        std::jthread searchThread;
};

} // namespace protocol

#endif /* UCI_HPP_ */
