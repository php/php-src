--TEST--
GH-22214: opcache.dups_fix must not keep a duplicate function with a different definition
--INI--
opcache.enable=0
--EXTENSIONS--
opcache
--CONFLICTS--
server
--FILE--
<?php
$root = str_replace('.php', '', __FILE__);
$base = basename($root);

file_put_contents("$root-small.inc", <<<'PHP'
<?php
function test_gh22214_dup() {
    return func_num_args();
}
echo test_gh22214_dup(), "\n";
PHP
);

file_put_contents("$root-large.inc", <<<'PHP'
<?php
function test_gh22214_fill($a, $b, $c, $d, $e, $f, $g, $h) {
    return $a + $b + $c + $d + $e + $f + $g + $h;
}
function test_gh22214_dup() {
    $n = func_num_args();
    $a = $n + 1; $b = $n + 2; $c = $n + 3; $d = $n + 4;
    $e = $n + 5; $f = $n + 6; $g = $n + 7; $h = $n + 8;
    test_gh22214_fill(-1, -1, -1, -1, -1, -1, -1, -1);
    return "$a $b $c $d $e $f $g $h";
}
PHP
);

file_put_contents("$root-first.php", "<?php\nrequire '$root-small.inc';\n");
file_put_contents("$root-second.php", "<?php\nrequire '$root-large.inc';\nrequire '$root-small.inc';\n");

include "php_cli_server.inc";
php_cli_server_start(getenv('TEST_PHP_EXTRA_ARGS') . " -d opcache.enable=1 -d opcache.enable_cli=1 -d opcache.file_update_protection=0 -d opcache.dups_fix=1 -d display_errors=1 -d html_errors=0");

echo file_get_contents("http://" . PHP_CLI_SERVER_ADDRESS . "/$base-first.php");
$context = stream_context_create(["http" => ["ignore_errors" => true]]);
echo file_get_contents("http://" . PHP_CLI_SERVER_ADDRESS . "/$base-second.php", false, $context);
?>
--CLEAN--
<?php
$root = str_replace('.clean.php', '', __FILE__);
@unlink("$root-small.inc");
@unlink("$root-large.inc");
@unlink("$root-first.php");
@unlink("$root-second.php");
?>
--EXPECTF--
0

Fatal error: Cannot redeclare function test_gh22214_dup() (previously declared in %sgh22214_002-large.inc:5) in %sgh22214_002-small.inc on line 2
