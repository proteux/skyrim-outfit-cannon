Scriptname ObjectReference extends Form Hidden

string Function GetDisplayName() native

Form Function GetBaseObject() native

ObjectReference Function GetLinkedRef(Keyword akKeyword = None) native

float Function GetDistance(ObjectReference akOther) native

int Function GetItemCount(Form akItem) native

int Function GetNumItems() native

Form Function GetNthForm(int index) native

bool Function Is3DLoaded() native

bool Function IsInInterior() native

Location Function GetCurrentLocation() native

Function AddItem(Form akItem, int aiCount = 1, bool abSilent = false) native

Function RemoveItem(Form akItemToRemove, int aiCount = 1, bool abSilent = false, ObjectReference akOtherContainer = None) native

Function RemoveAllItems(ObjectReference akTransferTo = None, bool abKeepOwnership = false, bool abRemoveQuestItems = false) native
