--TEST--
FPM: user.ini scan stays within doc_root boundaries
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

$workDir = __DIR__ . '/user-ini-boundary';
foreach (['site', 'site-evil/app', 'inside/app'] as $dir) {
    @mkdir($workDir . '/' . $dir, 0777, true);
}
foreach (['site-evil/app', 'inside/app'] as $dir) {
    file_put_contents($workDir . '/' . $dir . '/info.php', '<?php echo ini_get("memory_limit");');
}
file_put_contents($workDir . '/site-evil/.user.ini', "memory_limit=66M\n");
file_put_contents($workDir . '/inside/.user.ini', "memory_limit=44M\n");

$cfg = <<<EOT
[global]
error_log = {{FILE:LOG}}
[unconfined]
listen = {{ADDR}}
pm = static
pm.max_children = 1
EOT;

$tester = new FPM\Tester($cfg, '');
$tester->start(iniEntries: ['user_ini.cache_ttl' => '0']);
$tester->expectLogStartNotices();
$tester
    ->request(scriptFilename: $workDir . '/site-evil/app/info.php', headers: ['DOCUMENT_ROOT' => $workDir . '/site'])
    ->expectBody('128M');
$tester
    ->request(scriptFilename: $workDir . '/inside/app/info.php', headers: ['DOCUMENT_ROOT' => $workDir . '/inside'])
    ->expectBody('44M');
$tester->terminate();
$tester->close();

?>
Done
--EXPECT--
Done
--CLEAN--
<?php
require_once "tester.inc";
FPM\Tester::clean();
$workDir = __DIR__ . '/user-ini-boundary';
foreach (['site-evil/app/info.php', 'inside/app/info.php', 'site-evil/.user.ini', 'inside/.user.ini'] as $file) {
    @unlink($workDir . '/' . $file);
}
foreach (['site-evil/app', 'inside/app', 'site', 'site-evil', 'inside', ''] as $dir) {
    @rmdir($workDir . '/' . $dir);
}
?>
