#include <geo3dml/Geo3DML.h>
#define UUID_IMPLEMENTATION
#include "uuid.h"

using namespace geo3dml;

std::string Object::NewID() {
	uuid id;
	char strId[37] = {'\0'};
	for (int attempt = 0; attempt < 3; ++attempt) {
		uuid4_generate(&id);
		bool allZero = true;
		for (int i = 0; i < 16; ++i) {
			if (id.bytes[i] != 0) {
				allZero = false;
				break;
			}
		}
		if (!allZero) {
			return std::string(uuid_to_string(&id, strId));
		}
	}
	return std::string();
}

Object::Object() {
	id_ = NewID();
}

Object::~Object() {

}

const std::string& Object::GetID() const {
	return id_;
}

void Object::SetID(const std::string& id) {
	id_ = id;
}
