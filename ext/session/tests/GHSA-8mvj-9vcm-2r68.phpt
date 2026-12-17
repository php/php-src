--TEST--
GHSA-8mvj-9vcm-2r68 (Strict mode files handler stats paths outside save_path)
--EXTENSIONS--
session
--SKIPIF--
<?php include('skipif.inc'); ?>
--INI--
session.save_handler=files
session.use_cookies=0
session.use_strict_mode=1
session.cache_limiter=
--FILE--
<?php
$savePath = __DIR__ . '/GHSA-8mvj-9vcm-2r68';
mkdir($savePath . '/sess_x', 0777, true);
touch($savePath . '/sess_existing');
session_save_path($savePath);

function probe(string $id): void {
    session_id($id);
    var_dump(session_start(), session_id() === $id);
    session_destroy();
}

probe('x/../../' . basename(__FILE__));
probe('x/../../missing');
probe('existing');
probe('missing');
?>
--CLEAN--
<?php
$savePath = __DIR__ . '/GHSA-8mvj-9vcm-2r68';
foreach (glob($savePath . '/sess_*') as $file) {
    is_dir($file) ? rmdir($file) : unlink($file);
}
@rmdir($savePath);
?>
--EXPECT--
bool(true)
bool(false)
bool(true)
bool(false)
bool(true)
bool(true)
bool(true)
bool(false)
