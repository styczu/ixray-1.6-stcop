#pragma once

#include "../../xrUI/Widgets/UIWindow.h"
#include "../../xrUI/Widgets/UIWndCallback.h"
#include "../../xrUI/ui_defs.h"

bool IsInventoryGridDisabled();
void SetInventoryGridDisabledScript(bool disabled);

class CUICellContainer;
class CUIScrollBar;
class CUIStatic;
class CUICellItem;
class CUIDragItem;
class CUIFrameWindow;
class CUIOutfitDragDropList;

struct CUICell{
							CUICell					()						{m_item=NULL; Clear();}

		CUICellItem*		m_item;
		bool				m_bMainItem;

		void				SetItem					(CUICellItem* itm, bool bMain)		{m_item = itm; VERIFY(m_item);m_bMainItem = bMain;}
		bool				Empty					()						{return m_item == NULL;}
		bool				MainItem				()						{return m_bMainItem;}
		void				Clear					();
		bool				operator ==				(const CUICell& C) const{return (m_item == C.m_item);}
};

typedef xr_vector<CUICell>			UI_CELLS_VEC;
typedef UI_CELLS_VEC::iterator		UI_CELLS_VEC_IT;

// What dropping an item at a given position does: merge it into a similar stack,
// place it at the cell it points at, or hand it to automatic placement.
enum EDropPreview
{
	dpMerge,
	dpPlace,
	dpAuto,
};

class CUIDragDropListEx :public CUIWindow, public CUIWndCallback
{
private:
	typedef CUIWindow inherited;

	enum{	
		flGroupSimilar		=	(1<<0),
		flAutoGrow			=	(1<<1),
		flCustomPlacement	=	(1<<2),
		flVerticalPlacement	=	(1<<3),
		flAlwaysShowScroll	=	(1<<4),
		flVirtualCells		=	(1<<5),
		// No scroll bar at all: not drawn, not clickable and not taking width from the
		// cells. The wheel still scrolls the list whenever there is a range to scroll.
		flHideScrollBar		=	(1<<6),
		// The cell comes from the screen height and the capacity from the window,
		// see FitCellsToWindow.
		flFitCells			=	(1<<7),
		// One column a slot: an item goes to the top cell of its column and is
		// centred down it (the quick slots, where a 1x1 item shares a 1x2 slot).
		flColumnCentred		=	(1<<8),
		// Stack equal items regardless of the slot they came from (NPC trade lists).
		GroupAcrossSlots	=	(1<<9),
	};
	Flags16					m_flags;
	Ivector2				m_orig_cell_capacity;
	// screen_cell_sizes: screen height -> square cell in screen pixels.
	xr_vector<std::pair<int, int>>	m_fit_cell_sizes;
	Ivector2				m_virtual_cells_alignment;
	bool					m_bConditionProgBarVisible;
	u32						m_contentGeneration = 1;
protected:
	CUICellItem*			m_selected_item;
	CUICellContainer*		m_container;
	CUIScrollBar*			m_vScrollBar;
	CUIFrameWindow*			m_selectorFrame = nullptr;
	bool					m_selector_shown = false;

	virtual void			OnScrollV				(CUIWindow* w, void* pData);
	virtual void			OnItemStartDragging		(CUIWindow* w, void* pData);
	virtual void			OnItemDrop				(CUIWindow* w, void* pData);
	virtual void			OnItemSelected			(CUIWindow* w, void* pData);
	virtual void			OnItemLButtonClick		(CUIWindow* w, void* pData);
	virtual void			OnItemRButtonClick		(CUIWindow* w, void* pData);
	virtual void			OnItemDBClick			(CUIWindow* w, void* pData);
	virtual void			OnItemFocusReceived		(CUIWindow* w, void* pData);
	virtual void			OnItemFocusLost			(CUIWindow* w, void* pData);
	virtual void			OnItemFocusedUpdate		(CUIWindow* w, void* pData);
	
public:
	static CUIDragItem*		m_drag_item;
							CUIDragDropListEx	();
	virtual					~CUIDragDropListEx	();
				// scroll_profile picks the section of scroll_bar.xml the vertical bar takes
				// its look and, for a vertical bar, its width from. Left alone every list
				// keeps the shared "default" one.
				void		InitDragDropList		(Fvector2 pos, Fvector2 size, LPCSTR scroll_profile = "default");

	typedef					xr_delegate<bool(CUICellItem*)>			DRAG_CELL_EVENT;
	typedef					xr_delegate<void(CUIDragItem*, bool)>	DRAG_ITEM_EVENT;
	typedef					xr_delegate<void(CUIDragDropListEx*)>	CONTENT_RESET_EVENT;

	DRAG_CELL_EVENT			m_f_item_drop;
	DRAG_CELL_EVENT			m_f_item_start_drag;
	DRAG_CELL_EVENT			m_f_item_db_click;
	DRAG_CELL_EVENT			m_f_item_selected;
	DRAG_CELL_EVENT			m_f_item_lbutton_click;
	DRAG_CELL_EVENT			m_f_item_rbutton_click;
	DRAG_CELL_EVENT			m_f_item_focus_received;
	DRAG_CELL_EVENT			m_f_item_focus_lost;
	DRAG_CELL_EVENT			m_f_item_focused_update;
	DRAG_ITEM_EVENT			m_f_drag_event;
	CONTENT_RESET_EVENT		m_f_content_reset;

	u32						back_color;

			bool			HasCells			() const;
	bool TryResizeItem(CUICellItem* Item, const Ivector2& Size);
	const	Ivector2&		CellsCapacity		();
			void			SetCellsCapacity	(const Ivector2 c);
			void			SetStartCellsCapacity(const Ivector2 c){m_orig_cell_capacity=c;SetCellsCapacity(c);};
			void			ResetCellsCapacity	(){VERIFY(ItemsCount()==0);SetCellsCapacity(m_orig_cell_capacity);};
	 const	Fvector2&		CellSize			();
			void			SetCellSize			(const Ivector2 new_sz);
			void			SetScreenCellSize	(int px);
	const	Fvector2&		CellsSpacing		();
			void			SetCellsSpacing		(const Ivector2& new_sz);
			void			SetCellsVertAlignment(xr_string alignment);
			void			SetCellsHorizAlignment(xr_string alignment);

	const	Ivector2		GetVirtualCellsAlignment() {return m_virtual_cells_alignment;};

			int				ScrollPos			();
			void			ReinitScroll		();
			void			GetClientArea		(Frect& r);
			Fvector2		GetDragItemPosition	();

			void			SetAutoGrow			(bool b);
			bool			IsAutoGrow			();
			void			SetGrouping			(bool b);
			bool			IsGrouping			();
			void			SetGroupAcrossSlots(bool Enabled) { m_flags.set(GroupAcrossSlots, Enabled); }
			bool			GetGroupAcrossSlots() const { return m_flags.test(GroupAcrossSlots); }
			void			SetCustomPlacement	(bool b);
			bool			GetCustomPlacement	();
			void			SetVerticalPlacement(bool b);
			bool			GetVerticalPlacement();
			void			SetAlwaysShowScroll	(bool b);
			void			SetHideScrollBar	(bool b);
			// Enables fitting with a "height:px height:px" table; FitCellsToWindow
			// applies it once the rest of the list is set up.
			void			SetFitCellSizes		(LPCSTR table);
			void			FitCellsToWindow	();
			// Where the container sits in the list: centred across for a fitted list,
			// and down as well when its capacity is fixed; the top left corner otherwise.
			Fvector2		ContainerOrigin		();
			bool			GetFitCells			() {return !!m_flags.test(flFitCells);};
			bool			GetColumnCentred	() {return !!m_flags.test(flColumnCentred);};
			void			SetColumnCentred	(bool b) {m_flags.set(flColumnCentred, b);};
			bool			GetVirtualCells		();
			void			SetVirtualCells		(bool b);

			bool			GetConditionProgBarVisibility() {return m_bConditionProgBarVisible;};
			void			SetConditionProgBarVisibility(bool b) {m_bConditionProgBarVisible = b;};
public:
			// items management
			virtual void	SetItem				(CUICellItem* itm); //auto
			virtual bool	SetItem				(CUICellItem* itm, Fvector2 abs_pos);  // start at cursor pos
			virtual void	SetItem				(CUICellItem* itm, Ivector2 cell_pos); // start at cell
			// A cell entering the list takes the grid size it asks for here; true if it
			// changed.
			bool			FitGridSize			(CUICellItem* itm);
			// Puts a placed cell back with the grid size it asks for now: where it was if
			// it still fits, else in the first free place.
			void			RefitItem			(CUICellItem* itm);
	virtual EDropPreview	PredictDrop			(CUICellItem* itm, const Fvector2& abs_pos, Irect& out_cells, CUICellItem* skip = nullptr);
					bool	CanSetItem			(CUICellItem* itm);
			
			u32				ItemsCount			();
			CUICellItem*	GetItemAtPos		(Fvector2 abs_pos);
			CUICellItem*	GetItemIdx			(u32 idx);
			// Cells from this row-major index on refuse an item put at the cursor and draw
			// no drop preview; -1 leaves every cell usable. Automatic placement still takes
			// them, so a list with more items than usable cells keeps them all. Items in
			// such cells move to a free usable one when there is one.
			void			SetUsableCells		(int count);
	virtual CUICellItem*	RemoveItem			(CUICellItem* itm, bool force_root);
			void			CreateDragItem		(CUICellItem* itm);

			void			DestroyDragItem		();
			static void		EndDragSession		();
			static void		FlushPendingDragItemDestroy();
			void			ClearAll(bool bDestroy, xr_vector<u16> IgnoredItemsIds = {}); // FFx0001
			void			Compact				();
			bool			IsOwner				(CUICellItem* itm);
			void			clear_select_armament();
			Ivector2		PickCell			(const Fvector2& abs_pos);
			CUICell&		GetCellAt			(const Ivector2& pos);
			CUICellContainer* GetContainer		() { return m_container; }; //Alundaio
			CUICellItem*	GetSelectedItem		(){ return m_selected_item; }
			void			ClearSelectedItem	() { m_selected_item = nullptr; }
			void			DeselectSelected	();

			u32				ContentGeneration	() const { return m_contentGeneration; }
			void			BumpContentGeneration();

public:
	//UIWindow overriding
	virtual		void		Draw				();
	virtual		void		Update				();
	virtual		bool		OnMouseAction		(float x, float y, EUIMessages mouse_action);
	virtual		void		SendMessage			(CUIWindow* pWnd, s16 msg, void* pData = NULL);

				void		OnDragEvent			(CUIDragItem* drag_item, bool b_receive);
				
	// Controller UI
				bool		MoveSelector		(eUIDirection4 dir);
				bool		MoveSelectorToItem	(CUICellItem* pItem);
				void		InitSelector		(const char* texture_name);
				void		SetControllerFocusIn(Irect selectorPos);
				void		SetControllerFocusOut();
				void		UpdateSelector		();
	virtual CUIWindow* ui_cast_window() { return this; }
	virtual CUIOutfitDragDropList* ui_cast_outfit_dragdrop_list() { return nullptr; }
};

class CUICellContainer final :public CUIWindow
{
	friend class CUIDragDropListEx;
	friend class CUIDragDropReferenceList;

private:
	typedef CUIWindow inherited;
	ui_shader					hShader;
	ui_shader					hPreviewShader;
	UI_CELLS_VEC				m_cells_to_draw;
protected:
	CUIDragDropListEx*			m_pParentDragDropList;
	bool						m_isInventoryGridDisabled;

	// Selector for controller
	Irect						m_selectorArea; // Selector can occupy 1 or several cells

	Ivector2					m_cellsCapacity;			//count		(col,	row)

	// One cell has to cover a whole number of screen pixels or neighbouring items
	// gape and overlap by one after rasterization. The screen sizes are the truth;
	// the UI-base ones are only what CUIWindow positions have to be expressed in.
	//
	// When positive m_screenCellSize is the whole geometry: one square cell of exactly this many
	// screen pixels, from screen_cell_size in XML. Zero means derive it from the raw
	// UI base size below, the way every layout without the attribute does.
	int							m_screenCellSize;
	Ivector2					m_cellSizeRaw;				//UI base	(width, height) as read from XML
	Ivector2					m_cellSpacingRaw;			//UI base	(width, height) as read from XML
	Ivector2					m_cellSizeScreen;			//screen px	(width, height) whole pixels
	Ivector2					m_cellSpacingScreen;		//screen px	(width, height) whole pixels
	Fvector2					m_cellSize;					//UI base	m_cellSizeScreen / scale
	Fvector2					m_cellSpacing;				//UI base	m_cellSpacingScreen / scale
	Fvector2					m_metricsScale;				//scale the four above were built at

	// Owns CUICellItem widgets placed via PlaceItemAtPos. Cells are never AutoDelete:
	// lifetime ends only through ClearAll / RemoveItem + UIInventoryInvalidation::DestroyCell
	UI_CELLS_VEC				m_cells;

	void						GetTexUVLT			(Fvector2& uv, u32 col, u32 row, u8 select_mode);
	void						ReinitSize			();
	void UpdateItemBounds(CUICellItem* Item, const Ivector2& Position);
	u32							GetCellsInRange		(const Irect& rect, UI_CELLS_VEC& res);

public:							
								CUICellContainer	(CUIDragDropListEx* parent);
	virtual						~CUICellContainer	();
	
	// ovorontsov: beware cellcontainer could have no cells at all
				bool			HasCells			() const { return m_cells.size() > 0; }
				void			ResetSelector		();
				void			TrySetSelector		(const Irect& selector);
				bool			MoveSelector		(eUIDirection4 dir);
				const Irect&	GetSelectorArea		() const { R_ASSERT(HasCells());  return m_selectorArea; }

	IC const	Ivector2&		CellsCapacity		()								{return m_cellsCapacity;};	

				CUICell&		GetCellAt			(const Ivector2& pos);
				Ivector2		PickCell			(const Fvector2& abs_pos);
				bool			ValidCell			(const Ivector2& pos) const;

	virtual CUIWindow* ui_cast_window() { return this; }

protected:
	virtual		void			Draw				();
	virtual		void			Update				();
				void			DrawDropPreview		(const Irect& tgt_cells, const Fvector2& draw_lt, const Fvector2& f_len, const Fvector2& sp_len);

				void			SetCellsCapacity	(const Ivector2& c);
	IC const	Fvector2&		CellSize			()								{return m_cellSize;};	
				void			SetCellSize			(const Ivector2& new_sz);
				void			SetScreenCellSize	(int px);
	IC const	Fvector2&		CellsSpacing		()								{return m_cellSpacing;};	
				void			SetCellsSpacing		(const Ivector2& new_sz);
	IC const	Ivector2&		CellSizeScreen		()								{return m_cellSizeScreen;};
	IC const	Ivector2&		CellsSpacingScreen	()								{return m_cellSpacingScreen;};

				// The single place the grid step enters geometry: offset of a cell's top
				// left corner from the container origin, in UI base units.
				Fvector2		CellOffsetUI		(const Ivector2& cell_pos) const;
				// CellOffsetUI of an item of `size` cells at `cell_pos`, moved down to the
				// middle of the cells below it in its column (whole screen pixels).
				Fvector2		ColumnCentredOffsetUI(const Ivector2& cell_pos, const Ivector2& size) const;
				// Rebuilds the four metrics above from the current UI scale. True when
				// they changed, which means the caller owes a ReinitSize + RefreshItemsPos.
				bool			UpdateCellMetrics	();
				void			RefreshItemsPos		();
				Ivector2		TopVisibleCell		();
				Ivector2		GetItemPos			(CUICellItem* itm);
				Ivector2		FindFreeCell		(const Ivector2& size);
				bool			HasFreeSpace		(const Ivector2& size);
				bool			IsRoomFree			(const Ivector2& pos, const Ivector2& size, const CUICellItem* ignore = nullptr);
				bool			IsRoomUsable		(const Ivector2& pos, const Ivector2& size) const;
				int				m_usableCells = -1;	// see CUIDragDropListEx::SetUsableCells
				
				bool			AddSimilar			(CUICellItem* itm);
				CUICellItem*	FindSimilar			(CUICellItem* itm, CUICellItem* skip = nullptr);

				void			PlaceItemAtPos		(CUICellItem* itm, Ivector2& cell_pos);
				CUICellItem*	RemoveItem			(CUICellItem* itm, bool force_root);

				void			Grow				();
				void			Shrink				();
				void			ClearAll			(bool bDestroy, xr_vector<u16> IgnoredItemsIds = {}); // FFx0001
				void			clear_select_armament();

				void			ValidateSelector	();
};
