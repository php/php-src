--TEST--
TaskManager is registered at module startup
--EXTENSIONS--
task
--FILE--
<?php
$manager = new TaskManager(3);
var_dump($manager->getWorkerCount());
var_dump((new ReflectionClass(TaskManager::class))->isInternal());
?>
--EXPECT--
int(3)
bool(true)
