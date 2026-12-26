--TEST--
GHSA-8mvj-9vcm-2r68 (SessionHandler::destroy() unlinks paths outside save_path)
--EXTENSIONS--
session
--SKIPIF--
<?php include('skipif.inc'); ?>
--INI--
session.save_handler=files
session.use_cookies=0
session.use_strict_mode=0
session.cache_limiter=
--FILE--
<?php
$savePath = __DIR__ . '/GHSA-8mvj-9vcm-2r68-destroy';
$victim = __DIR__ . '/GHSA-8mvj-9vcm-2r68-destroy.txt';
mkdir($savePath . '/sess_x', 0777, true);
touch($savePath . '/sess_other');
touch($victim);
session_save_path($savePath);

$handler = new SessionHandler();
session_set_save_handler($handler);
session_start();
var_dump($handler->destroy('x/../../' . basename($victim)), file_exists($victim));
var_dump($handler->destroy('other'), file_exists($savePath . '/sess_other'));
?>
--CLEAN--
<?php
$savePath = __DIR__ . '/GHSA-8mvj-9vcm-2r68-destroy';
foreach (glob($savePath . '/sess_*') as $file) {
    is_dir($file) ? rmdir($file) : unlink($file);
}
@rmdir($savePath);
@unlink(__DIR__ . '/GHSA-8mvj-9vcm-2r68-destroy.txt');
?>
--EXPECT--
bool(false)
bool(true)
bool(true)
bool(false)
