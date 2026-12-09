--TEST--
FFI/JIT 079: JIT restart keeps preloaded ids and mints a new id for cached types
--EXTENSIONS--
ffi
opcache
zend_test
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') die('skip not for Windows');
?>
--CONFLICTS--
server
--FILE--
<?php
$state = __DIR__ . "/079_state.tmp";
@unlink($state);

$php = getenv("TEST_PHP_EXECUTABLE") ?: PHP_BINARY;
$resolved = realpath($php);
if ($resolved !== false) {
    $php = $resolved;
}
$port = 18971;
$address = "127.0.0.1:" . $port;
$ext = ini_get("extension_dir");
$suffix = PHP_SHLIB_SUFFIX;
$cmd = [$php, "-n"];
foreach (["opcache" => true, "ffi" => false, "zend_test" => false] as $name => $zend) {
    $path = $ext . DIRECTORY_SEPARATOR . $name . "." . $suffix;
    if (file_exists($path)) {
        $cmd[] = "-d";
        $cmd[] = ($zend ? "zend_extension=" : "extension=") . $path;
    }
}
array_push(
    $cmd,
    "-d", "ffi.enable=1",
    "-d", "opcache.enable=1",
    "-d", "opcache.enable_cli=1",
    "-d", "opcache.protect_memory=1",
    "-d", "opcache.file_cache_only=0",
    "-d", "opcache.jit=tracing",
    "-d", "opcache.jit_buffer_size=32M",
    "-d", "opcache.jit_hot_loop=1",
    "-d", "opcache.jit_hot_func=0",
    "-d", "opcache.jit_hot_return=0",
    "-d", "opcache.jit_hot_side_exit=0",
    "-d", "ffi.preload=" . __DIR__ . "/079_restart.h",
    "-t", __DIR__,
    "-S", $address,
);
$err = __DIR__ . "/079_server.err";
@unlink($err);
$proc = proc_open($cmd, [0 => ["file", "/dev/null", "r"], 1 => ["file", $err, "a"], 2 => ["file", $err, "a"]], $pipes, __DIR__, null, ["suppress_errors" => true]);
if ($proc === false) {
    echo "unable to start " . $php . "\n";
    return;
}
$fp = null;
for ($i = 0; $i < 60; $i++) {
    usleep(50000);
    $status = proc_get_status($proc);
    if (!($status && $status["running"])) {
        echo "server is not running\n";
        echo is_file($err) ? file_get_contents($err) : "";
        proc_close($proc);
        return;
    }
    $fp = @fsockopen("127.0.0.1", $port);
    if ($fp) {
        break;
    }
}
if (!$fp) {
    echo "unable to connect\n";
    echo is_file($err) ? file_get_contents($err) : "";
    proc_terminate($proc);
    proc_close($proc);
    return;
}
fclose($fp);

$context = stream_context_create(["http" => ["timeout" => 10]]);
for ($i = 0; $i < 2; $i++) {
    $body = @file_get_contents("http://$address/079_restart.php", false, $context);
    echo $body === false ? "no response\n" : $body;
}

proc_terminate($proc);
proc_close($proc);
@unlink($state);
@unlink($err);
?>
--CLEAN--
<?php
@unlink(__DIR__ . "/079_state.tmp");
@unlink(__DIR__ . "/079_server.err");
?>
--EXPECT--
first
int(10)
int(15)
bool(true)
preload-stable
cached-new
int(10)
int(15)
