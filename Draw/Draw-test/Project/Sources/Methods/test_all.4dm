//%attributes = {"invisible":true}
// tools/run_4d_tests.py runs everything. With --dataless, the tests that need records are skipped.
If (Application info.headless)
	ON ERR CALL("test_on_4d_error"; ek global)
	test_step("test_conformance")
	test_step("test_errors")
	test_step("test_objects")
	test_step("test_files")
	If (Data file#"")
		test_step("test_records")
		test_step("test_references")
	Else   // --dataless, as in the Build and Test workflow: 4D cannot save a record
		LOG EVENT(Into system standard outputs; "skip test_records and test_references: no data file\n"; Information message)
	End if 
	test_step("test_component")
	test_step("test_extensions")
	test_step("test_pdf")
	test_step("test_manual")
	test_step("test_migration")
	test_step("test_workers")
	LOG EVENT(Into system standard outputs; "PASS\n"; Information message)
End if 
