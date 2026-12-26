<?php

namespace Apache2Handler;

require_once 'response.inc';

class Tester
{
    /**
     * File extension for the server configuration.
     */
    const FILE_EXT_CONF = 'conf';

    /**
     * File extension for php.ini.
     */
    const FILE_EXT_INI = 'ini';

    /**
     * File extension for error log.
     */
    const FILE_EXT_LOG_ERR = 'err.log';

    /**
     * File extension for PID file.
     */
    const FILE_EXT_PID = 'pid';

    /**
     * Directory extension for document root.
     */
    const DIR_EXT_DOCROOT = 'docroot';

    /**
     * Name of the script that is requested by default.
     */
    const DEFAULT_SCRIPT = 'index.php';

    /**
     * Modules that the server cannot run without.
     */
    const REQUIRED_MODULES = ['unixd', 'authz_core'];

    /**
     * Log patterns that are never expected.
     */
    const LOG_ERROR_PATTERNS = [
        '/exit signal \w+/',
        '/Sanitizer|runtime error:/',
        '/Assertion .* failed/',
        '/Bailed out without a bailout address/',
        '/zend_mm_heap corrupted/',
        '/memory leaks detected/',
    ];

    /**
     * @var array
     */
    static private array $supportedFiles = [
        self::FILE_EXT_CONF,
        self::FILE_EXT_INI,
        self::FILE_EXT_LOG_ERR,
        self::FILE_EXT_PID,
    ];

    /**
     * @var bool
     */
    private bool $debug;

    /**
     * Configuration template
     *
     * @var string
     */
    private string $configTemplate;

    /**
     * The PHP code to execute or files to create in document root
     *
     * @var string|array
     */
    private string|array $code;

    /**
     * @var string
     */
    private string $fileName;

    /**
     * @var resource
     */
    private $masterProcess;

    /**
     * @var int|null
     */
    private ?int $port = null;

    /**
     * @var string|null
     */
    private ?string $error = null;

    /**
     * Position of the first error log line that has not been read yet
     *
     * @var int
     */
    private int $logPosition = 0;

    /**
     * Error log lines that have been read but not checked yet
     *
     * @var string[]
     */
    private array $logLines = [];

    /**
     * Clean all the created files up
     *
     * @param int $backTraceIndex
     */
    static public function clean($backTraceIndex = 1)
    {
        $filePrefix = self::getCallerFileName($backTraceIndex);
        if (str_ends_with($filePrefix, 'clean.')) {
            $filePrefix = substr($filePrefix, 0, -6);
        }

        foreach (self::$supportedFiles as $fileExtension) {
            if (is_file($filePrefix . $fileExtension)) {
                unlink($filePrefix . $fileExtension);
            }
        }
        foreach (glob($filePrefix . '*', GLOB_ONLYDIR) as $dirPath) {
            self::removeDir($dirPath);
        }
    }

    /**
     * Remove directory with all its content.
     *
     * @param string $dirPath
     */
    static private function removeDir(string $dirPath)
    {
        foreach (scandir($dirPath) as $name) {
            if ($name === '.' || $name === '..') {
                continue;
            }
            $path = $dirPath . '/' . $name;
            if (is_dir($path) && ! is_link($path)) {
                self::removeDir($path);
            } else {
                unlink($path);
            }
        }
        rmdir($dirPath);
    }

    /**
     * @param int $backTraceIndex
     *
     * @return string
     */
    static private function getCallerFileName(int $backTraceIndex = 1): string
    {
        $backtrace = debug_backtrace();
        if (isset($backtrace[$backTraceIndex]['file'])) {
            $filePath = $backtrace[$backTraceIndex]['file'];
        } else {
            $filePath = __FILE__;
        }

        return substr($filePath, 0, -strlen(pathinfo($filePath, PATHINFO_EXTENSION)));
    }

    /**
     * Get the directory where PHP was built.
     *
     * @return string
     */
    static private function getBuildDir(): string
    {
        $phpPath = getenv('TEST_PHP_EXECUTABLE');
        if ($phpPath && is_file(dirname($phpPath, 3) . '/Makefile')) {
            return dirname($phpPath, 3);
        }

        return dirname(__DIR__, 3);
    }

    /**
     * Find the built Apache module.
     *
     * @return bool|string
     */
    static public function findModule(): bool|string
    {
        /* user provided PATH or "no" to disable */
        $modulePath = getenv('TEST_APACHE_MODULE');
        if ($modulePath === "no") {
           return false;
        } else if ($modulePath) {
            return is_file($modulePath) ? $modulePath : false;
        }

        /* check that mod_php is built; e.g. that libphp.so is NOT from sapi/embed */
        $objPath = self::getBuildDir() . '/sapi/apache2handler/mod_php.lo';
        if (!is_file($objPath)) {
           return false;
        }

        foreach (['/libs/libphp.so', '/.libs/libphp.so'] as $relativePath) {
            $modulePath = self::getBuildDir() . $relativePath;
            if (is_file($modulePath)) {
                return $modulePath;
            }
        }

        return false;
    }

    /**
     * Query the apxs that the module was built with.
     *
     * @param string $name
     *
     * @return string|null
     */
    static private function queryApxs(string $name): ?string
    {
        static $apxs = null;

        if ($apxs === null) {
            $apxs     = 'apxs';
            $makefile = self::getBuildDir() . '/Makefile';
            if (is_file($makefile) && preg_match('/^APXS = (\S+)$/m', file_get_contents($makefile), $matches)) {
                $apxs = $matches[1];
            }
        }

        $value = shell_exec(escapeshellarg($apxs) . ' -q ' . escapeshellarg($name) . ' 2>/dev/null');

        return is_string($value) && trim($value) !== '' ? trim($value) : null;
    }

    /**
     * Find the httpd binary.
     *
     * @return bool|string
     */
    static public function findExecutable(): bool|string
    {
        static $httpdPath = null;

        if ($httpdPath !== null) {
            return $httpdPath;
        }

        $httpdPaths = [];
        if (getenv('TEST_APACHE_HTTPD')) {
            $httpdPaths[] = getenv('TEST_APACHE_HTTPD');
        } else {
            $sbinDir = self::queryApxs('SBINDIR');
            $target  = self::queryApxs('TARGET');
            if ($sbinDir && $target) {
                $httpdPaths[] = $sbinDir . '/' . $target;
            }
            foreach (['httpd', 'apache2'] as $name) {
                foreach (explode(':', getenv('PATH') . ':/usr/sbin:/usr/local/sbin') as $dir) {
                    $httpdPaths[] = $dir . '/' . $name;
                }
            }
        }
        foreach ($httpdPaths as $path) {
            if (is_file($path) && is_executable($path)) {
                return $httpdPath = $path;
            }
        }

        return $httpdPath = false;
    }

    /**
     * Find the directory with the server modules.
     *
     * @return bool|string
     */
    static public function findModuleDir(): bool|string
    {
        static $moduleDir = null;

        if ($moduleDir === null) {
            $moduleDir = getenv('TEST_APACHE_MODULE_DIR') ?: self::queryApxs('LIBEXECDIR');
            if ( ! $moduleDir || ! is_dir($moduleDir)) {
                $moduleDir = false;
            }
        }

        return $moduleDir;
    }

    /**
     * Get the names of the modules that are compiled in the httpd binary.
     *
     * @return array
     */
    static private function getStaticModules(): array
    {
        static $modules = null;

        if ($modules === null) {
            $modules = [];
            exec(escapeshellarg(self::findExecutable()) . ' -l 2>/dev/null', $lines);
            foreach ($lines as $line) {
                if (preg_match('/^\s+(?:mod_)?(\w+)\.c$/', $line, $matches)) {
                    $modules[] = $matches[1];
                }
            }
        }

        return $modules;
    }

    /**
     * Get the path of the shared module.
     *
     * @param string $name
     *
     * @return string|null
     */
    static private function getSharedModule(string $name): ?string
    {
        $path = self::findModuleDir() . '/mod_' . $name . '.so';

        return is_file($path) ? $path : null;
    }

    /**
     * Check whether the server module is compiled in or can be loaded.
     *
     * @param string $name
     *
     * @return bool
     */
    static private function hasModule(string $name): bool
    {
        return in_array($name, self::getStaticModules()) || self::getSharedModule($name) !== null;
    }

    /**
     * Get the name of the MPM to use.
     *
     * @return string|null
     */
    static private function getMpm(): ?string
    {
        $staticMpms = array_intersect(['prefork', 'worker', 'event'], self::getStaticModules());
        if ($staticMpms) {
            return reset($staticMpms);
        }
        $mpm = getenv('TEST_APACHE_MPM');
        if ( ! $mpm) {
            // Thread safe builds are tested with a threaded MPM if it is available
            $mpm = PHP_ZTS && self::getSharedModule('mpm_event') !== null ? 'event' : 'prefork';
        }

        return self::getSharedModule('mpm_' . $mpm) !== null ? $mpm : null;
    }

    /**
     * Get the sanitizer runtime libraries that the module needs but httpd does not load.
     *
     * @return string|null List for LD_PRELOAD or null if a runtime is not available.
     */
    static private function getPreload(): ?string
    {
        static $preload = false;

        if ($preload !== false) {
            return $preload;
        }
        if (getenv('TEST_APACHE_PRELOAD') !== false) {
            return $preload = getenv('TEST_APACHE_PRELOAD');
        }

        $module  = escapeshellarg(self::findModule());
        $symbols = shell_exec("nm -D --undefined-only $module 2>/dev/null");
        if ( ! is_string($symbols) || ! preg_match_all('/ U __(asan|msan|tsan|ubsan)_/', $symbols, $matches)) {
            return $preload = '';
        }

        // The runtime is the one that is linked to the PHP binary running the tests.
        $libraries = shell_exec('ldd ' . escapeshellarg(PHP_BINARY) . " $module 2>/dev/null");
        $runtimes  = [];
        foreach (array_unique($matches[1]) as $sanitizer) {
            if (
                ! in_array($sanitizer, ['asan', 'ubsan']) ||
                ! is_string($libraries) ||
                ! preg_match("/=> (\S*lib$sanitizer\.so\S*)/", $libraries, $runtimeMatches)
            ) {
                return $preload = null;
            }
            $runtimes[] = $runtimeMatches[1];
        }
        // The address sanitizer runtime has to be the first one.
        sort($runtimes);

        return $preload = implode(':', $runtimes);
    }

    /**
     * Skip test if the server cannot be started with the built module.
     */
    static public function skipIfNotSupported()
    {
        if ( ! self::findModule()) {
            die('skip Apache module not built');
        }
        if ( ! self::findExecutable()) {
            die('skip httpd binary not found');
        }
        if ( ! self::findModuleDir()) {
            die('skip httpd module directory not found');
        }
        $mpm = self::getMpm();
        if ($mpm === null) {
            die('skip MPM not available');
        }
        if ($mpm !== 'prefork' && ! PHP_ZTS) {
            die("skip $mpm MPM requires thread safe build");
        }
        self::skipIfModuleNotAvailable(...self::REQUIRED_MODULES);
        if (self::getPreload() === null) {
            die('skip sanitizer runtime cannot be loaded to httpd');
        }
    }

    /**
     * Skip test if any of the server modules is not available.
     *
     * @param string ...$names
     */
    static public function skipIfModuleNotAvailable(string ...$names)
    {
        foreach ($names as $name) {
            if ( ! self::hasModule($name)) {
                die("skip $name module not available");
            }
        }
    }

    /**
     * Tester constructor.
     *
     * @param string       $configTemplate Configuration added to the base server configuration.
     * @param string|array $code           Default script code or file names with their contents.
     * @param string|null  $fileName
     * @param bool|null    $debug
     */
    public function __construct(
        string $configTemplate = '',
        string|array $code = '',
        ?string $fileName = null,
        ?bool $debug = null
    ) {
        $this->configTemplate = $configTemplate;
        $this->code           = $code;
        $this->fileName       = $fileName ?: self::getCallerFileName();
        $this->debug          = $debug !== null ? $debug : (bool)getenv('TEST_APACHE_DEBUG');
    }

    /**
     * Start the server
     *
     * @param array      $extraArgs  Command extra arguments.
     * @param array      $iniEntries List of ini entries to use.
     * @param array|null $envVars    List of env variable to execute the server with or null to use the current ones.
     *
     * @return bool
     */
    public function start(
        array $extraArgs = [],
        array $iniEntries = [],
        ?array $envVars = null,
    ) {
        $this->makeSourceFiles();
        $this->createIni($iniEntries);
        $configFile = $this->createConfig();
        $logFile    = $this->getFile(self::FILE_EXT_LOG_ERR);
        $desc       = [0 => ['file', '/dev/null', 'r'], 1 => ['file', $logFile, 'a'], 2 => ['file', $logFile, 'a']];

        // The log of a previous run must not be read
        if (is_file($logFile)) {
            unlink($logFile);
        }
        $this->logPosition = 0;
        $this->logLines    = [];

        $cmd = [self::findExecutable(), '-f', $configFile, '-DNO_DETACH'];
        $cmd = array_merge($cmd, $extraArgs);
        $this->trace('Starting the server using command:', $cmd, true);

        if ($envVars === null) {
            $envVars = getenv();
        }
        // Use only the created php.ini
        $envVars['PHP_INI_SCAN_DIR'] = '';
        if (self::getPreload()) {
            $envVars['LD_PRELOAD'] = self::getPreload();
            // The server does not free everything on exit
            $envVars['ASAN_OPTIONS'] = ltrim(($envVars['ASAN_OPTIONS'] ?? '') . ':detect_leaks=0', ':');
        }

        $this->masterProcess = proc_open($cmd, $desc, $pipes, null, $envVars);
        register_shutdown_function(
            function ($masterProcess) {
                if (is_resource($masterProcess)) {
                    @proc_terminate($masterProcess);
                    while (proc_get_status($masterProcess)['running']) {
                        usleep(10000);
                    }
                }
            },
            $this->masterProcess
        );

        return true;
    }

    /**
     * Execute request.
     *
     * @param string      $query
     * @param array       $headers
     * @param string|null $uri
     * @param string|null $method
     * @param string|null $body
     * @param int         $readTimeout
     *
     * @return Response
     */
    public function request(
        string $query = '',
        array $headers = [],
        ?string $uri = null,
        ?string $method = null,
        ?string $body = null,
        int $readTimeout = 30,
    ): Response {
        if ($this->hasError()) {
            return $this->createResponse(expectInvalid: true);
        }

        $method ??= is_null($body) ? 'GET' : 'POST';
        $uri    ??= '/' . self::DEFAULT_SCRIPT;
        if ($query !== '') {
            $uri .= '?' . $query;
        }
        $headers = array_merge(['Host' => 'localhost', 'Connection' => 'close'], $headers);
        if ( ! is_null($body) && ! isset($headers['Transfer-Encoding'])) {
            $headers['Content-Length'] ??= strlen($body);
        }

        $data = "$method $uri HTTP/1.1\r\n";
        foreach ($headers as $name => $value) {
            $data .= "$name: $value\r\n";
        }
        $data .= "\r\n" . $body;

        $responses = $this->rawRequest($data, null, $readTimeout, $method === 'HEAD');

        return $responses[0] ?? $this->createResponse();
    }

    /**
     * Send raw data and get all the responses received before the server closes the connection.
     *
     * @param string   $data
     * @param int|null $expectedCount Expected number of responses.
     * @param int      $readTimeout
     * @param bool     $noBody        Whether the responses have no body.
     *
     * @return Response[]
     */
    public function rawRequest(
        string $data,
        ?int $expectedCount = null,
        int $readTimeout = 30,
        bool $noBody = false
    ): array {
        if ($this->hasError()) {
            return [];
        }

        $this->trace('Request', $data);

        $socket = @stream_socket_client('tcp://' . $this->getAddr(), $errorCode, $errorMessage, 5);
        if ( ! $socket) {
            $this->error("Connection failed: $errorMessage");

            return [];
        }
        stream_set_timeout($socket, $readTimeout);
        fwrite($socket, $data);
        $data = stream_get_contents($socket);
        if (stream_get_meta_data($socket)['timed_out']) {
            $this->error('Reading of the response timed out');
        }
        fclose($socket);

        $responses = [];
        while ($data !== '' && $data !== false) {
            $responses[] = $response = $this->createResponse($data, noBody: $noBody);
            if ($this->debug) {
                $response->debugOutput();
            }
            $data = $response->getRemainingData();
        }
        if ($expectedCount !== null && count($responses) !== $expectedCount) {
            $this->error("Expected $expectedCount responses but received " . count($responses));
        }

        return $responses;
    }

    /**
     * Terminate master process
     */
    public function terminate()
    {
        proc_terminate($this->masterProcess);
    }

    /**
     * Close the process resources and check that the server has not failed.
     *
     * @param bool $terminate
     */
    public function close($terminate = false)
    {
        if ($terminate) {
            $this->terminate();
        }
        proc_close($this->masterProcess);

        if ( ! $this->hasError()) {
            foreach ($this->getLogLines(true) as $line) {
                foreach (self::LOG_ERROR_PATTERNS as $pattern) {
                    if (preg_match($pattern, $line)) {
                        $this->error("The server failed: $line");
                        break 2;
                    }
                }
            }
        }
        if ($this->hasError()) {
            $this->printLogs();
        }
    }

    /**
     * Create a php.ini file.
     *
     * @param array $iniEntries
     *
     * @return string
     */
    private function createIni(array $iniEntries): string
    {
        $content = '';
        foreach ($iniEntries + ['html_errors' => '0'] as $iniEntryName => $iniEntryValue) {
            $content .= $iniEntryName . '=' . $iniEntryValue . "\n";
        }

        return $this->makeFile(self::FILE_EXT_INI, $content);
    }

    /**
     * Create a config file.
     *
     * @return string
     */
    private function createConfig(): string
    {
        $mpm    = self::getMpm();
        $config = [
            'ServerRoot "' . __DIR__ . '"',
            'ServerName localhost',
            'Listen ' . $this->getAddr(),
            'PidFile "' . $this->getFile(self::FILE_EXT_PID) . '"',
            'DefaultRuntimeDir "' . $this->getDocRoot() . '"',
            'ErrorLog "' . $this->getFile(self::FILE_EXT_LOG_ERR) . '"',
            'LogLevel notice',
            'Timeout 10',
        ];
        foreach (array_merge(['mpm_' . $mpm], self::REQUIRED_MODULES) as $name) {
            $config[] = $this->getLoadModule($name);
        }
        $config[] = 'LoadModule php_module "' . self::findModule() . '"';
        $config[] = 'PHPINIDir "' . $this->getFile(self::FILE_EXT_INI) . '"';
        $config[] = 'StartServers 1';
        if ($mpm === 'prefork') {
            $config[] = 'MinSpareServers 1';
            $config[] = 'MaxSpareServers 1';
            $config[] = 'MaxRequestWorkers 1';
        } else {
            $config[] = 'ServerLimit 1';
            $config[] = 'ThreadsPerChild 2';
            $config[] = 'MaxRequestWorkers 2';
        }
        $config[] = 'DocumentRoot "' . $this->getDocRoot() . '"';
        $config[] = '<Directory "' . $this->getDocRoot() . '">';
        $config[] = '    AllowOverride None';
        $config[] = '    Require all granted';
        $config[] = '</Directory>';
        $config[] = '<FilesMatch "\.php$">';
        $config[] = '    SetHandler application/x-httpd-php';
        $config[] = '</FilesMatch>';
        $config[] = $this->processTemplate($this->configTemplate);

        return $this->makeFile(self::FILE_EXT_CONF, implode("\n", array_filter($config)) . "\n");
    }

    /**
     * Process template string.
     *
     * @param string $template
     *
     * @return string
     */
    private function processTemplate(string $template)
    {
        $vars = [
            'DOCROOT' => ['getDocRoot'],
            'DIR'     => ['makeDir'],
            'LOAD'    => ['getLoadModule'],
        ];

        return preg_replace_callback(
            '/{{([A-Z]+)(?::(\w+))?}}/',
            function ($matches) use ($vars) {
                $varName = $matches[1];
                if ( ! isset($vars[$varName])) {
                    $this->error("Invalid config variable $varName");

                    return 'INVALID';
                }
                $varValue     = $vars[$varName];
                $functionName = array_shift($varValue);
                if (isset($matches[2])) {
                    $varValue[] = $matches[2];
                }

                return call_user_func_array([$this, $functionName], $varValue);
            },
            $template
        );
    }

    /**
     * Get the directive that loads the server module if it is not compiled in.
     *
     * @param string $name
     *
     * @return string
     */
    private function getLoadModule(string $name): string
    {
        if (in_array(str_replace('mpm_', '', $name), self::getStaticModules())) {
            return '';
        }
        $path = self::getSharedModule($name);
        if ($path === null) {
            $this->error("Module $name not found");

            return '';
        }

        return 'LoadModule ' . $name . '_module "' . $path . '"';
    }

    /**
     * @return string
     */
    public function getAddr(): string
    {
        return '127.0.0.1:' . $this->getPort();
    }

    /**
     * Get the port that the server listens on.
     *
     * @return int
     */
    public function getPort(): int
    {
        if ($this->port === null) {
            $server     = stream_socket_server('tcp://127.0.0.1:0');
            $this->port = (int)substr(strrchr(stream_socket_get_name($server, false), ':'), 1);
            fclose($server);
        }

        return $this->port;
    }

    /**
     * Get file path for resource file.
     *
     * @param string $extension
     *
     * @return string
     */
    private function getFile(string $extension): string
    {
        return $this->fileName . $extension;
    }

    /**
     * Create a resource file.
     *
     * @param string $extension
     * @param string $content
     *
     * @return string
     */
    private function makeFile(string $extension, string $content = ''): string
    {
        $filePath = $this->getFile($extension);
        file_put_contents($filePath, $content);

        $this->trace('Created file: ' . $filePath, $content);

        return $filePath;
    }

    /**
     * Create a resource directory.
     *
     * @param string $extension
     *
     * @return string
     */
    public function makeDir(string $extension): string
    {
        $dirPath = $this->getFile($extension);
        if ( ! is_dir($dirPath)) {
            mkdir($dirPath);
        }

        return $dirPath;
    }

    /**
     * Get the document root directory.
     *
     * @return string
     */
    public function getDocRoot(): string
    {
        return $this->makeDir(self::DIR_EXT_DOCROOT);
    }

    /**
     * Create the source code files in the document root.
     */
    private function makeSourceFiles(): void
    {
        $files = is_array($this->code) ? $this->code : [self::DEFAULT_SCRIPT => $this->code];
        foreach ($files as $name => $content) {
            $filePath = $this->getDocRoot() . '/' . $name;
            file_put_contents($filePath, $content);
            $this->trace('Created file: ' . $filePath, $content);
        }
    }

    /**
     * Create a new response.
     *
     * @param string|null $data
     * @param bool        $expectInvalid
     * @param bool        $noBody
     *
     * @return Response
     */
    private function createResponse(
        ?string $data = null,
        bool $expectInvalid = false,
        bool $noBody = false
    ): Response {
        return new Response($this, $data, $expectInvalid, $noBody);
    }

    /**
     * Get the error log lines.
     *
     * @param bool $all Whether to get all lines or just those that have not been read yet.
     *
     * @return string[]
     */
    private function getLogLines(bool $all = false): array
    {
        $logFile = $this->getFile(self::FILE_EXT_LOG_ERR);
        if ($all) {
            return is_file($logFile) ? file($logFile, FILE_IGNORE_NEW_LINES) : [];
        }
        $content = is_file($logFile) ? (string)file_get_contents($logFile, false, null, $this->logPosition) : '';
        // The last line might not be complete yet.
        $length = strrpos($content, "\n");
        if ($length === false) {
            return [];
        }
        $this->logPosition += $length + 1;

        return explode("\n", substr($content, 0, $length));
    }

    /**
     * Print all logs.
     */
    public function printLogs(): void
    {
        $logFile = $this->getFile(self::FILE_EXT_LOG_ERR);
        if (is_file($logFile)) {
            echo "LOGS:\n";
            echo "---------------------------------------\n";
            echo file_get_contents($logFile);
            echo "---------------------------------------\n";
        }
    }

    /**
     * Display error. The logs are printed when the server is closed.
     *
     * @param string $msg Error message.
     *
     * @return false
     */
    public function error(string $msg): bool
    {
        $this->error = 'ERROR: ' . $msg . "\n";

        echo $this->error;

        return false;
    }

    /**
     * Check whether any error was set.
     *
     * @return bool
     */
    private function hasError()
    {
        return ! is_null($this->error);
    }

    /**
     * Expect log pattern in the log lines that have not been checked yet.
     *
     * @param string $pattern        Log pattern
     * @param int    $timeoutSeconds Timeout in seconds for the log line to be written.
     *
     * @return bool
     */
    public function expectLogPattern(string $pattern, int $timeoutSeconds = 10): bool
    {
        if ($this->hasError()) {
            return false;
        }

        $startTime = microtime(true);
        do {
            // Check the status first so the last lines of the stopped server are read.
            $running = proc_get_status($this->masterProcess)['running'];
            array_push($this->logLines, ...$this->getLogLines());
            while ($this->logLines) {
                $line = array_shift($this->logLines);
                $this->trace('LOG LINE: ' . $line);
                if (preg_match($pattern, $line)) {
                    return true;
                }
            }
            usleep(10000);
        } while ($running && microtime(true) - $startTime < $timeoutSeconds);

        return $this->error("The log does not contain pattern $pattern");
    }

    /**
     * Expect log starting notices.
     *
     * @return bool
     */
    public function expectLogStartNotices(): bool
    {
        return $this->expectLogPattern('/resuming normal operations/', 60);
    }

    /**
     * Expect log terminating notices.
     *
     * @return bool
     */
    public function expectLogTerminatingNotices(): bool
    {
        return $this->expectLogPattern('/caught SIGTERM, shutting down/', 60);
    }

    /**
     * Trace execution by printing supplied message only in debug mode.
     *
     * @param string            $title     Trace title to print if supplied.
     * @param string|array|null $message   Message to print.
     * @param bool              $isCommand Whether message is a command array.
     */
    private function trace(
        string $title,
        string|array|null $message = null,
        bool $isCommand = false
    ): void {
        if ($this->debug) {
            echo "\n";
            echo ">>> $title\n";
            if (is_array($message)) {
                if ($isCommand) {
                    echo implode(' ', $message) . "\n";
                } else {
                    print_r($message);
                }
            } elseif ($message !== null) {
                echo $message . "\n";
            }
        }
    }
}
