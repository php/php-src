--TEST--
GH-25926 (Runtime opcache.jit change leaves JIT disabled and options dangling for later requests)
--EXTENSIONS--
opcache
--SKIPIF--
<?php
if (!(opcache_get_status()['jit']['on'] ?? false)) die('skip JIT is not available');
?>
--CONFLICTS--
server
--FILE--
<?php
include __DIR__ . '/../php_cli_server.inc';
$ini = getenv('TEST_PHP_EXTRA_ARGS') . ' -d opcache.enable=1 -d opcache.enable_cli=1 -d opcache.jit=tracing -d opcache.jit_buffer_size=64M';
$ext = ini_get('extension_dir');
if (file_exists($ext . DIRECTORY_SEPARATOR . (PHP_OS_FAMILY === 'Windows' ? 'php_opcache.dll' : 'opcache.so'))) {
    $ini .= ' -d extension_dir=' . $ext . ' -d zend_extension=opcache';
}
php_cli_server_start($ini);

$url = 'http://' . PHP_CLI_SERVER_ADDRESS . '/jit/gh25926_server.php';
foreach (['disable', 'garbage', '1265'] as $value) {
    echo file_get_contents($url . '?jit=' . $value);
    echo file_get_contents($url);
}
?>
--EXPECT--
string(7) "tracing"
string(7) "tracing"
bool(true)
bool(true)
int(5)
int(4)
bool(false)
string(7) "tracing"
bool(true)
bool(true)
int(5)
int(4)
bool(false)
string(7) "tracing"
bool(true)
bool(true)
int(5)
int(4)
