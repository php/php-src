--TEST--
FPM: user.ini cache does not share an entry across DOCUMENT_ROOTs
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

$workDir = __DIR__ . '/user-ini-cache';
foreach (['a/site', 'a/inside/app', 'b/site', 'b/inside/app'] as $dir) {
    @mkdir($workDir . '/' . $dir, 0777, true);
}
foreach (['a', 'b'] as $case) {
    file_put_contents($workDir . '/' . $case . '/inside/app/info.php', '<?php echo ini_get("memory_limit");');
    file_put_contents($workDir . '/' . $case . '/inside/.user.ini', "memory_limit=44M\n");
}

$cfg = <<<EOT
[global]
error_log = {{FILE:LOG}}
[unconfined]
listen = {{ADDR}}
pm = static
pm.max_children = 1
EOT;

$tester = new FPM\Tester($cfg, '');
$tester->start(iniEntries: ['user_ini.cache_ttl' => '300']);
$tester->expectLogStartNotices();
foreach ([
    ['a', 'site', '128M'], ['a', 'inside', '44M'], ['a', 'site', '128M'],
    ['b', 'inside', '44M'], ['b', 'site', '128M'], ['b', 'inside', '44M'],
] as [$case, $root, $expected]) {
    $tester
        ->request(
            scriptFilename: $workDir . '/' . $case . '/inside/app/info.php',
            headers: ['DOCUMENT_ROOT' => $workDir . '/' . $case . '/' . $root],
        )
        ->expectBody($expected);
}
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
$workDir = __DIR__ . '/user-ini-cache';
foreach (['a', 'b'] as $case) {
    @unlink($workDir . '/' . $case . '/inside/app/info.php');
    @unlink($workDir . '/' . $case . '/inside/.user.ini');
    foreach (['inside/app', 'inside', 'site', ''] as $dir) {
        @rmdir($workDir . '/' . $case . '/' . $dir);
    }
}
@rmdir($workDir);
?>
