//=======
// Map.h
//=======

// Copyright 2026, Sven Bieg (svenbieg@outlook.de)
// https://github.com/svenbieg/Database

#pragma once


//=======
// Using
//=======

#include "Collections/map.hpp"
#include "Concurrency/ReadLock.h"
#include "Concurrency/WriteLock.h"
#include "Storage/Database/Internal/MapGroup.h"
#include "Storage/Database/Internal/MapItem.h"
#include "Storage/Database/Internal/MapUpdate.h"
#include "Storage/Database/Database.h"
#include "Storage/Encoding/Unsigned.h"


//===========
// Namespace
//===========

namespace Storage::Database {


//=====
// Map
//=====

template <class _key_t, class _value_t>
class Map: public Entry
{
public:
	// Settings
	static const WORD GROUP_SIZE=10;
	static const UINT MAP_TYPE=ENTRY_TYPE('MAP');

	// Forward-Declarations
	class ItemGroup;
	class ParentGroup;

	// Using
	using _map_t=Map<_key_t, _value_t>;
	using _map_item_t=Internal::MapItem<_key_t, _value_t>;
	using _map_group_t=Internal::MapGroup<_key_t, _value_t>;
	using _map_update_t=Internal::MapUpdate<_key_t, _value_t>;
	using Dwarf=Storage::Encoding::Dwarf;
	using ReadLock=Concurrency::ReadLock;
	using WriteLock=Concurrency::WriteLock;
	using Unsigned=Storage::Encoding::Unsigned;

	// Friends
	friend Entry;
	friend ItemGroup;
	friend Object;
	friend ParentGroup;

	// Con-/Destructors
	static inline Handle<Map> Create(Database* Database, UINT Id)
		{
		return Entry::Create<Map>(Database, Id);
		}
	static inline Handle<Map> Create(Editor* Editor)
		{
		return Object::Create<Map>(Editor);
		}

	// Common
	BOOL Remove(_key_t const& Key);
	BOOL Remove(Editor* Editor, _key_t const& Key);
	BOOL Set(_key_t const& Key, _value_t const& Value);
	BOOL Set(Editor* Editor, _key_t const& Key, _value_t const& Value);

	// Entry
	SIZE_T ReadFromStream(InputStream* Stream)override;
	SIZE_T WriteToStream(OutputStream* Stream)override;

private:
	// Item-Group
	class ItemGroup
		{
		public:
			// Modification
			static Status Remove(Editor* Editor, _map_t* Map, _key_t const& Key);
			static Status Set(Editor* Editor, _map_t* Map, _key_t const& Key, _value_t const& Value);

			// Entry
			static SIZE_T ReadFromStream(_map_t* Map, InputStream* Stream);
			static SIZE_T WriteToStream(_map_t* Map, OutputStream* Stream);
		};

	// Parent-Group
	class ParentGroup
		{
		public:
			// Modification
			static Status Set(Editor* Editor, _map_t* Map, _key_t const& Key, _value_t const& Value, BOOL Again);

			// Entry
			static SIZE_T ReadFromStream(_map_t* Map, InputStream* Stream);
			static SIZE_T WriteToStream(_map_t* Map, OutputStream* Stream);

		private:
			// Common
			static VOID AddChild(Editor* Editor, _map_t* Map, _map_t* Child);
			static Handle<_map_t> GetChild(_map_t* Map, WORD Position);
			static WORD GetItemPosition(_map_t* Map, _key_t const& Key, WORD* Position, BOOL MustExist);
			static WORD GetNearestSpace(_map_t* Map, WORD Group);
			static VOID MoveChildren(Editor* Editor, _map_t* Map, WORD Source, WORD Destination, WORD Count);
			static VOID MoveEmptySlot(Editor* Editor, _map_t* Map, WORD Source, WORD Destination);
			static VOID RemoveChild(Editor* Editor, _map_t* Map, _key_t const& Key);
			static BOOL ShiftChildren(Editor* Editor, _map_t* Map, WORD Position, WORD Count);
			static BOOL SplitChild(Editor* Editor, _map_t* Map, WORD Position);
			static VOID UpdateLast(Editor* Editor, _map_t* Map, WORD Position);
		};

	// Using
	using _item_map_t=Collections::map<_key_t, Handle<_map_item_t>, WORD, GROUP_SIZE>;
	using _group_map_t=Collections::map<_key_t, Handle<_map_group_t>, WORD, GROUP_SIZE>;

	// Con-/Destructors
	Map(Database* Database, UINT Id);
	Map(Editor* Editor);

	// Common
	_key_t const& FirstKey()
		{
		if(m_Level==0)
			return m_Items[0]->Key;
		return m_Groups[0]->First;
		}
	WORD GetChildCount()
		{
		if(m_Level==0)
			return m_Items.get_count();
		return m_Groups.get_count();
		}
	_key_t const& LastKey()
		{
		if(m_Level==0)
			{
			WORD child_count=m_Items.get_count();
			return m_Items[child_count-1]->Key;
			}
		WORD child_count=m_Groups.get_count();
		return m_Groups[child_count-1]->Last;
		}
	Status SetInternal(Editor* Editor, _key_t const& Key, _value_t const& Value)
		{
		if(m_Level==0)
			return ItemGroup::Set(Editor, Key, Value);
		return ParentGroup::Set(Editor, Key, Value);
		}
	VOID SetLevel(WORD Level)
		{
		m_Items.clear();
		m_Groups.clear();
		m_Level=Level;
		}
	_item_map_t m_Items;
	_group_map_t m_Groups;
	WORD m_Level;
	UINT m_Sequence;
};


//========
// Common
//========

template <class _key_t, class _value_t>
BOOL Map<_key_t, _value_t>::Remove(_key_t const& key)
{
auto editor=m_Database->Edit();
BOOL removed=Remove(editor, key);
if(removed)
	editor->Save();
return removed;
}

template <class _key_t, class _value_t>
BOOL Map<_key_t, _value_t>::Remove(Editor* editor, _key_t const& key)
{
throw NotImplementedException();
}

template <class _key_t, class _value_t>
BOOL Map<_key_t, _value_t>::Set(_key_t const& key, _value_t const& value)
{
auto editor=m_Database->Edit();
BOOL set=Set(editor, key, value);
if(set)
	editor->Save();
return set;
}

template <class _key_t, class _value_t>
BOOL Map<_key_t, _value_t>::Set(Editor* editor, _key_t const& key, _value_t const& value)
{
if(m_Level==0)
	{
	Status status=ItemGroup::Set(editor, this, key, value);
	if(status==Status::Overflow)
		{
		auto child=_map_t::Create(editor);
		for(auto item: m_Items)
			ItemGroup::Set(editor, child, item->Key, item->Value);
		auto group=_map_group_t::Create();
		group->First=child->FirstKey();
		group->Last=child->LastKey();
		group->Map=child;
		group->Sequence=m_Sequence++;
		m_Groups.set(group->First, group);
		m_Items.clear();
		m_Level=1;
		if(m_Record)
			{
			Internal::MapUpdateLevel<_key_t, _value_t>::Create(this, m_Level);
			Internal::MapUpdateAddChild<_key_t, _value_t>::Create(this, child);
			}
		Entry::Invalidate(editor);
		return true;
		}
	return status==Status::Success;
	}
Status status=ParentGroup::Set(editor, this, key, value);
throw NotImplementedException();
return false;
}


//=======
// Entry
//=======

template <class _key_t, class _value_t>
SIZE_T Map<_key_t, _value_t>::ReadFromStream(InputStream* stream)
{
WriteLock lock(m_Mutex);
SIZE_T size=0;
size+=Entry::ReadFromStream(stream);
size+=Dwarf::Read(stream, &m_Level);
if(m_Level==0)
	{
	size+=ItemGroup::ReadFromStream(this, stream);
	}
else
	{
	size+=ParentGroup::ReadFromStream(this, stream);
	}
return size;
}

template <class _key_t, class _value_t>
SIZE_T Map<_key_t, _value_t>::WriteToStream(OutputStream* stream)
{
ReadLock lock(m_Mutex);
SIZE_T size=0;
size+=Entry::WriteToStream(stream);
size+=Dwarf::Write(stream, m_Level);
if(m_Level==0)
	{
	size+=ItemGroup::WriteToStream(this, stream);
	}
else
	{
	size+=ParentGroup::WriteToStream(this, stream);
	}
return size;
}


//==========================
// Con-/Destructors Private
//==========================

template <class _key_t, class _value_t>
Map<_key_t, _value_t>::Map(Database* database, UINT id):
Entry(database, id, MAP_TYPE),
m_Level(-1),
m_Sequence(0)
{
m_Record=Record::Create(m_Volume, m_Id);
ReadFromStream(m_Record);
m_Record->SkipUpdates();
_map_update_t::ReadFromStream(this, m_Record);
}

template <class _key_t, class _value_t>
Map<_key_t, _value_t>::Map(Editor* editor):
Entry(editor, MAP_TYPE),
m_Level(0),
m_Sequence(0)
{}

}