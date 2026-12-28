--TEST--
GH-26299 (Tracing JIT: segfault on static method call after the parent class file was modified)
--CREDITS--
Fneufneu
--EXTENSIONS--
opcache
--CONFLICTS--
server
--FILE--
<?php
$dir = __DIR__ . '/gh26299';
@mkdir($dir);

file_put_contents($dir . '/parent.php', <<<'PHP'
<?php
class ParentClass {}
PHP);

file_put_contents($dir . '/child.php', <<<'PHP'
<?php
class Child extends ParentClass {
    public static function inner($i) {
        return $i;
    }
    public static function outer($i) {
        return user_function($i);
    }
    public static function loop() {
        for ($i = 0; $i < 200; $i++) {
            $r = self::outer(self::inner($i));
        }
        return $r;
    }
}
PHP);

file_put_contents($dir . '/index.php', <<<'PHP'
<?php
require __DIR__ . '/parent.php';
require __DIR__ . '/child.php';
function user_function($i) { return $i; }
array_map('Child::inner', range(1, 200));
echo Child::loop(), PHP_EOL;
PHP);

$mtime = time() - 3600;
foreach (['parent.php', 'child.php', 'index.php'] as $file) {
    touch($dir . '/' . $file, $mtime);
}

include __DIR__ . '/../php_cli_server.inc';
$ini = trim((string) getenv('TEST_PHP_EXTRA_ARGS'));
$ini .= ($ini !== '' ? ' ' : '') . '-d opcache.enable=1 -d opcache.enable_cli=1 -d opcache.file_update_protection=0'
    . ' -d opcache.revalidate_freq=0 -d opcache.jit=tracing -d opcache.jit_buffer_size=64M'
    . ' -d opcache.jit_hot_loop=61 -d opcache.jit_hot_func=127 -d opcache.jit_hot_return=8 -d opcache.jit_hot_side_exit=8';
php_cli_server_start($ini);

$url = 'http://' . PHP_CLI_SERVER_ADDRESS . '/jit/gh26299/index.php';
echo file_get_contents($url);
echo file_get_contents($url);
touch($dir . '/parent.php', $mtime + 60);
echo file_get_contents($url);
?>
--CLEAN--
<?php
$dir = __DIR__ . '/gh26299';
foreach (['parent.php', 'child.php', 'index.php'] as $file) {
    @unlink($dir . '/' . $file);
}
@rmdir($dir);
?>
--EXPECT--
199
199
199
