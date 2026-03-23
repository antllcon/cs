#pragma once

#include <cctype>
#include <clocale>
#include <mutex>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#include <Windows.h>
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#else
#include <unistd.h>
#endif

class ConsoleEncoding
{
public:
    enum class Mode
    {
        Utf8,
        Utf16
    };

	struct Options
	{
		Mode mode;
		bool applyStdout;
		bool applyStderr;
		bool flushBeforeChange;

		constexpr Options() noexcept
			: mode(Mode::Utf8)
			, applyStdout(true)
			, applyStderr(true)
			, flushBeforeChange(true)
		{
		}

		constexpr explicit Options(Mode modeValue) noexcept
			: mode(modeValue)
			, applyStdout(true)
			, applyStderr(true)
			, flushBeforeChange(true)
		{
		}
	};

    ConsoleEncoding() : ConsoleEncoding(Options{}) {}

	explicit ConsoleEncoding(Mode mode)
		: ConsoleEncoding(Options(mode))
    {
    }

    explicit ConsoleEncoding(const Options& options)
    {
        std::unique_lock<std::mutex> lock(s_mutex);
        AssertIsModeSupported(options.mode);
        AcquireLocked(options);
    }

    ~ConsoleEncoding() noexcept
    {
        std::unique_lock<std::mutex> lock(s_mutex);
        ReleaseLocked();
    }

    ConsoleEncoding(const ConsoleEncoding&) = delete;
    ConsoleEncoding& operator=(const ConsoleEncoding&) = delete;
    ConsoleEncoding(ConsoleEncoding&&) = delete;
    ConsoleEncoding& operator=(ConsoleEncoding&&) = delete;

private:
    struct SharedState
    {
        bool initialized;
        std::size_t activeCount;
        Options appliedOptions;

#ifdef _WIN32
        UINT oldOutputCodePage;
        UINT oldInputCodePage;
        int oldStdoutMode;
        int oldStderrMode;
#else
        std::string oldLocale;
#endif

        constexpr SharedState() noexcept
            : initialized(false)
            , activeCount(0)
            , appliedOptions()
#ifdef _WIN32
            , oldOutputCodePage(0)
            , oldInputCodePage(0)
            , oldStdoutMode(-1)
            , oldStderrMode(-1)
#endif
        {
        }
    };

#ifdef _WIN32
    struct WindowsRollbackGuard
    {
        SharedState& stateRef;
        bool committed = false;

        explicit WindowsRollbackGuard(SharedState& state) noexcept : stateRef(state) {}

        ~WindowsRollbackGuard() noexcept
        {
            if (!committed)
            {
                Restore(stateRef.appliedOptions);
            }
        }

        void Restore(const Options& opts) const noexcept
        {
            if (opts.flushBeforeChange)
            {
                if (opts.applyStdout) std::fflush(stdout);
                if (opts.applyStderr) std::fflush(stderr);
            }

            if (opts.applyStderr && stateRef.oldStderrMode != -1)
            {
                (void)::_setmode(_fileno(stderr), stateRef.oldStderrMode);
            }

            if (opts.applyStdout && stateRef.oldStdoutMode != -1)
            {
                (void)::_setmode(_fileno(stdout), stateRef.oldStdoutMode);
            }

            (void)::SetConsoleOutputCP(stateRef.oldOutputCodePage);
            (void)::SetConsoleCP(stateRef.oldInputCodePage);
        }
    };
#endif

private:
    inline static std::mutex s_mutex;
    inline static SharedState s_state;

    bool m_active = false;

private:
    static void AssertIsModeSupported(Mode mode)
    {
#ifndef _WIN32
        if (mode == Mode::Utf16)
        {
            throw std::runtime_error("Режим UTF-16 поддерживается только в Windows");
        }
#else
        (void)mode;
#endif
    }

    static void AssertIsCompatibleMode(Mode mode)
    {
        if (s_state.activeCount > 0 && s_state.appliedOptions.mode != mode)
        {
            throw std::runtime_error(
                "Нельзя смешивать разные режимы кодировки в одном процессе");
        }
    }

    void AcquireLocked(const Options& options)
    {
        if (s_state.activeCount == 0)
        {
            InitializeLocked(options);
        }
        else
        {
            AssertIsCompatibleMode(options.mode);
        }

        ++s_state.activeCount;
        m_active = true;
    }

    void ReleaseLocked() noexcept
    {
        if (!m_active)
        {
            return;
        }

        if (s_state.activeCount > 0)
        {
            --s_state.activeCount;
        }

        m_active = false;

        if (s_state.activeCount == 0 && s_state.initialized)
        {
            RestoreLocked();
            s_state.initialized = false;

#ifndef _WIN32
            s_state.oldLocale.clear();
#endif
        }
    }

    static void InitializeLocked(const Options& options)
    {
        s_state.appliedOptions = options;

#ifdef _WIN32
        InitializeWindowsLocked();
#else
        InitializePosixLocked();
#endif

        s_state.initialized = true;
    }

#ifdef _WIN32
    static void InitializeWindowsLocked()
    {
        const auto& opts = s_state.appliedOptions;
        WindowsRollbackGuard guard(s_state);

        if (opts.flushBeforeChange)
        {
            if (opts.applyStdout) std::fflush(stdout);
            if (opts.applyStderr) std::fflush(stderr);
        }

        s_state.oldOutputCodePage = ::GetConsoleOutputCP();
        s_state.oldInputCodePage = ::GetConsoleCP();

        (void)::SetConsoleOutputCP(CP_UTF8);
        (void)::SetConsoleCP(CP_UTF8);

        if (opts.mode == Mode::Utf16)
        {
            if (opts.applyStdout)
            {
                int fdOut = _fileno(stdout);
                if (fdOut >= 0) s_state.oldStdoutMode = ::_setmode(fdOut, _O_U16TEXT);
            }

            if (opts.applyStderr)
            {
                int fdErr = _fileno(stderr);
                if (fdErr >= 0) s_state.oldStderrMode = ::_setmode(fdErr, _O_U16TEXT);
            }
        }

        guard.committed = true;
    }
#else
    static bool IsUtf8Locale(const char* localeName) noexcept
    {
        if (localeName == nullptr) return false;

        std::string value(localeName);
        for (char& ch : value)
        {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }

        return value.find("utf-8") != std::string::npos || value.find("utf8") != std::string::npos;
    }

    static void InitializePosixLocked()
    {
        const char* currentLocale = std::setlocale(LC_CTYPE, nullptr);
        if (currentLocale != nullptr)
        {
            s_state.oldLocale = currentLocale;
        }

        const char* envLocale = std::setlocale(LC_CTYPE, "");
        if (IsUtf8Locale(envLocale)) return;

        const char* candidates[] = {"C.UTF-8", "C.utf8", "en_US.UTF-8", "ru_RU.UTF-8"};
        for (const char* candidate : candidates)
        {
            if (IsUtf8Locale(std::setlocale(LC_CTYPE, candidate))) return;
        }
    }
#endif

    static void RestoreLocked() noexcept
    {
#ifdef _WIN32
        RestoreWindowsLocked();
#else
        RestorePosixLocked();
#endif
    }

#ifdef _WIN32
    static void RestoreWindowsLocked() noexcept
    {
        const auto& opts = s_state.appliedOptions;

        if (opts.flushBeforeChange)
        {
            if (opts.applyStdout) std::fflush(stdout);
            if (opts.applyStderr) std::fflush(stderr);
        }

        if (opts.mode == Mode::Utf16)
        {
            if (opts.applyStderr && s_state.oldStderrMode != -1)
            {
                (void)::_setmode(_fileno(stderr), s_state.oldStderrMode);
            }

            if (opts.applyStdout && s_state.oldStdoutMode != -1)
            {
                (void)::_setmode(_fileno(stdout), s_state.oldStdoutMode);
            }
        }

        (void)::SetConsoleOutputCP(s_state.oldOutputCodePage);
        (void)::SetConsoleCP(s_state.oldInputCodePage);
    }
#else
    static void RestorePosixLocked() noexcept
    {
        if (!s_state.oldLocale.empty())
        {
            (void)std::setlocale(LC_CTYPE, s_state.oldLocale.c_str());
        }
    }
#endif
};