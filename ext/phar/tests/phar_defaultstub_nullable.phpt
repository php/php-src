--TEST--
Phar stub methods default the CLI and web entry points independently
--EXTENSIONS--
phar
--INI--
phar.readonly=0
--FILE--
<?php
$phar = new Phar(__DIR__ . '/phar_defaultstub_nullable.phar');
$phar['index.php'] = 'index';
$phar['cli.php'] = 'cli';
$phar['web.php'] = 'web';

$cli = Phar::createDefaultStub('cli.php', 'index.php');
$web = Phar::createDefaultStub('index.php', 'web.php');
$default = Phar::createDefaultStub('index.php', 'index.php');

var_dump(Phar::createDefaultStub('cli.php', null) === $cli);
var_dump(Phar::createDefaultStub(null, 'web.php') === $web);
var_dump(Phar::createDefaultStub(webIndex: 'web.php') === $web);
var_dump(Phar::createDefaultStub(null, null) === $default);

// Each call must reset omitted or null entry points, even after a custom stub.
$phar->setDefaultStub('cli.php', null);
var_dump($phar->getStub() === $cli . "\r\n");
$phar->setDefaultStub(webIndex: 'web.php');
var_dump($phar->getStub() === $web . "\r\n");
$phar->setDefaultStub(null, null);
var_dump($phar->getStub() === $default . "\r\n");
?>
--CLEAN--
<?php
unlink(__DIR__ . '/phar_defaultstub_nullable.phar');
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
