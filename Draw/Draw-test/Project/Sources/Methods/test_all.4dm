//%attributes = {"invisible":true}
// tool4d --dataless --startup-method=test_all --project=…/Draw.4DProject
If (Application info.headless)
	ON ERR CALL("test_on_4d_error"; ek global)
	test_step("test_conformance")
	test_step("test_errors")
	test_step("test_objects")
	test_step("test_files")
	test_step("test_records")
	test_step("test_references")
	test_step("test_component")
	test_step("test_extensions")
	test_step("test_manual")
	test_step("test_migration")
	test_step("test_workers")
	LOG EVENT(Into system standard outputs; "PASS\n"; Information message)
End if 
