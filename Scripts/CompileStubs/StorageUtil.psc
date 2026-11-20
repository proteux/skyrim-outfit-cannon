Scriptname StorageUtil Hidden

int Function FormListAdd(Form ObjKey, string KeyName, Form value, bool allowDuplicate = true) global native

int Function FormListClear(Form ObjKey, string KeyName) global native

int Function FormListCount(Form ObjKey, string KeyName) global native

int Function FormListFind(Form ObjKey, string KeyName, Form value) global native

Form Function FormListGet(Form ObjKey, string KeyName, int index) global native

int Function GetIntValue(Form ObjKey, string KeyName, int missing = 0) global native

Function SetIntValue(Form ObjKey, string KeyName, int value) global native

Function UnsetIntValue(Form ObjKey, string KeyName) global native
