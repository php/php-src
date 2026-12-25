--TEST--
Phar::createDefaultStub() quotes filenames without executing embedded PHP
--EXTENSIONS--
phar
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') {
    die('skip backslash in a Phar entry name is platform-specific');
}
?>
--INI--
phar.readonly=0
--FILE--
<?php
$index = "entry'\\name.php";
$web = "web';\$GLOBALS['phar_stub_injected']=true;//";
$quoted = static fn (string $name): string => "'" . str_replace(['\\', "'"], ['\\\\', "\\'"], $name) . "'";
$stub = Phar::createDefaultStub($index, $web);

var_dump(str_contains($stub, '$web = ' . $quoted($web) . ';'));
var_dump(str_contains($stub, 'const START = ' . $quoted($index) . ';'));
preg_match('/const LEN = (\\d+);/', $stub, $match);
var_dump((int) $match[1] === strlen($stub) + 2);

$longStub = Phar::createDefaultStub(str_repeat("'", 400), str_repeat('\\', 400));
preg_match('/const LEN = (\\d+);/', $longStub, $match);
var_dump((int) $match[1] === strlen($longStub) + 2);

$control = "line\nquote'\"tab\t.php";
$controlStub = Phar::createDefaultStub($control);
var_dump(str_contains($controlStub, 'const START = ' . $quoted($control) . ';'));

$GLOBALS['phar_stub_injected'] = false;
$file = __DIR__ . '/phar_createdefaultstub_escaped_filenames.phar';
@unlink($file);
$phar = new Phar($file);
$runtimeIndex = "entry'php";
$phar->addFromString($runtimeIndex, '<?php echo "entry executed\\n";');
$phar->setStub(Phar::createDefaultStub($runtimeIndex, $web));
unset($phar);
include $file;
var_dump($GLOBALS['phar_stub_injected']);

try {
    Phar::createDefaultStub("index\0.php");
    echo "NUL accepted\n";
} catch (ValueError|PharException $e) {
    echo "NUL rejected\n";
}
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/phar_createdefaultstub_escaped_filenames.phar');
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
entry executed
bool(false)
NUL rejected
