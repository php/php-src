--TEST--
Phar::createDefaultStub() executes a quoted entry name without running filename contents
--EXTENSIONS--
phar
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') {
    die('skip Phar entry filename execution is platform-specific');
}
?>
--INI--
phar.readonly=0
--FILE--
<?php
$web = "web';\$GLOBALS['phar_stub_injected']=true;//";
$GLOBALS['phar_stub_injected'] = false;
$file = __DIR__ . '/phar_createdefaultstub_escaped_filenames_execution.phar';
@unlink($file);
$phar = new Phar($file);
$runtimeIndex = "entry'php";
$phar->addFromString($runtimeIndex, '<?php echo "entry executed\\n";');
$phar->setStub(Phar::createDefaultStub($runtimeIndex, $web));
unset($phar);
include $file;
var_dump($GLOBALS['phar_stub_injected']);

?>
--CLEAN--
<?php
@unlink(__DIR__ . '/phar_createdefaultstub_escaped_filenames_execution.phar');
?>
--EXPECT--
entry executed
bool(false)
