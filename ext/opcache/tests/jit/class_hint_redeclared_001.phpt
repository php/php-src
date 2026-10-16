--TEST--
Tracing JIT: class hint must not resolve to a class declared by another request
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
file_put_contents(__DIR__ . '/class_hint_redeclared_001_server.php', "<?php require __DIR__ . '/class_hint_redeclared.inc';");

include __DIR__ . '/../php_cli_server.inc';
php_cli_server_start(getenv('TEST_PHP_EXTRA_ARGS') . ' -d opcache.enable=1 -d opcache.enable_cli=1'
    . ' -d opcache.file_update_protection=0 -d opcache.jit=tracing -d opcache.jit_buffer_size=64M'
    . ' -d opcache.jit_hot_loop=61 -d opcache.jit_hot_func=127');

$url = 'http://' . PHP_CLI_SERVER_ADDRESS . '/jit/class_hint_redeclared_001_server.php?v=';
foreach ([1, 2, 2, 1] as $v) {
    echo file_get_contents($url . $v);
}
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/class_hint_redeclared_001_server.php');
?>
--EXPECT--
function: 300, trait: 300, closure: 300, parent: 300
function: 300, trait: 300, closure: 300, parent: 300
function: 300, trait: 300, closure: 300, parent: 300
function: 300, trait: 300, closure: 300, parent: 300
