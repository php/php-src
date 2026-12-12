--TEST--
FPM: GH-25782 - CPU usage in the access log is accurate for requests shorter than a clock tick
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

require_once "tester.inc";

/* Use about 5 ms of CPU time. With times() and 100 ticks per second, this was
 * logged as either 0% or about 200%, depending on whether a tick boundary
 * fell inside the request. */
$code = <<<EOT
<?php
function cpu_time() {
    \$r = getrusage();
    return \$r['ru_utime.tv_sec'] + \$r['ru_utime.tv_usec'] / 1e6 + \$r['ru_stime.tv_sec'] + \$r['ru_stime.tv_usec'] / 1e6;
}
\$begin = cpu_time();
while (cpu_time() - \$begin < 0.005);
echo "done";
EOT;

$cfg = <<<EOT
[global]
error_log = {{FILE:LOG:ERR}}
[unconfined]
listen = {{ADDR}}
access.log = {{FILE:LOG:ACC}}
access.format = "%C"
pm = static
pm.max_children = 1
EOT;

$tester = new FPM\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
for ($i = 0; $i < 3; $i++) {
    $tester->request()->expectBody('done');
}
$tester->terminate();
$tester->expectLogTerminatingNotices();
$tester->close();

foreach (explode("\n", trim($tester->getAccessLog())) as $cpu) {
    $cpu = (float) $cpu;
    echo ($cpu >= 20 && $cpu <= 150) ? "ok\n" : "unexpected CPU usage: $cpu\n";
}
?>
Done
--EXPECT--
ok
ok
ok
Done
--CLEAN--
<?php
require_once "tester.inc";
FPM\Tester::clean();
?>
