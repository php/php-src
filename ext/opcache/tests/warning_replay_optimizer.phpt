--TEST--
Opcache should record and replay optimizer warnings
--EXTENSIONS--
opcache
--INI--
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=disable
opcache.record_warnings=1
--FILE--
<?php
require __DIR__ . '/warning_replay_optimizer.inc';
require __DIR__ . '/warning_replay_optimizer.inc';
?>
--EXPECTF--
Warning: unexpected NAN value was coerced to string in %swarning_replay_optimizer.inc on line 2

Warning: unexpected NAN value was coerced to string in %swarning_replay_optimizer.inc on line 2

Warning: unexpected NAN value was coerced to bool in %s on line %d
NANaNANbyes

Warning: unexpected NAN value was coerced to string in %swarning_replay_optimizer.inc on line 2

Warning: unexpected NAN value was coerced to string in %swarning_replay_optimizer.inc on line 2

Warning: unexpected NAN value was coerced to bool in %s on line %d
NANaNANbyes
