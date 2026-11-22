-- Demo objects for checking how SQLTools draws its connected views (object tree and list, result grid,
-- execution plan, autocomplete, object viewer), at every screen scale.
-- Run as sqlt_test, from sqlplus: @UiDemoSchema.sql. It can be run again: it drops what it creates first.
-- The file stays ASCII (a BOM breaks sqlplus's first line); accented text is built with UNISTR.
-- The trigger needs CREATE TRIGGER, granted to sqlt_test by SYSTEM.

set define off
set feedback off
whenever sqlerror exit failure

begin
    for o in (select object_name, object_type from user_objects
              where object_name like 'UI\_DEMO%' escape '\'
                and object_type in ('TABLE', 'VIEW', 'SEQUENCE', 'PACKAGE', 'PROCEDURE', 'FUNCTION', 'TYPE', 'SYNONYM'))
    loop
        execute immediate 'drop ' || o.object_type || ' ' || o.object_name
            || case o.object_type when 'TABLE' then ' cascade constraints purge' when 'TYPE' then ' force' end;
    end loop;
end;
/

create sequence ui_demo_customer_seq start with 1000;
create sequence ui_demo_order_seq start with 1 cache 50;

create table ui_demo_customer (
    customer_id   number(10)     default ui_demo_customer_seq.nextval constraint ui_demo_customer_pk primary key,
    name          varchar2(100)  not null,
    city          varchar2(60),
    email         varchar2(200)  constraint ui_demo_customer_email_uk unique,
    credit_limit  number(12,2),
    created_on    date           default sysdate not null,
    notes         varchar2(4000),
    active        char(1)        default 'Y' not null constraint ui_demo_customer_active_ck check (active in ('Y', 'N'))
);

create table ui_demo_product (
    product_id    number(10)     constraint ui_demo_product_pk primary key,
    label         varchar2(200)  not null,
    unit_price    number(10,4)   not null,
    weight_kg     binary_double,
    description   clob,
    photo         blob
);

create table ui_demo_order (
    order_id      number(12)     default ui_demo_order_seq.nextval constraint ui_demo_order_pk primary key,
    customer_id   number(10)     not null constraint ui_demo_order_customer_fk references ui_demo_customer,
    ordered_at    timestamp(6)   default systimestamp not null,
    shipped_at    timestamp(6) with time zone,
    status        varchar2(20)   default 'NEW' not null
);

create table ui_demo_order_line (
    order_id      number(12)     constraint ui_demo_order_line_order_fk references ui_demo_order on delete cascade,
    line_no       number(4),
    product_id    number(10)     not null constraint ui_demo_order_line_product_fk references ui_demo_product,
    quantity      number(8,3)    not null,
    discount      number(5,2),
    constraint ui_demo_order_line_pk primary key (order_id, line_no)
);

create index ui_demo_customer_city_ix on ui_demo_customer (city, name);
create index ui_demo_order_customer_ix on ui_demo_order (customer_id, ordered_at);
create index ui_demo_order_status_ix on ui_demo_order (upper(status));
create bitmap index ui_demo_customer_active_bx on ui_demo_customer (active);

-- Enough rows to scroll and sort, with NULLs, long text, accents and negative or large numbers.
insert into ui_demo_customer (name, city, email, credit_limit, created_on, notes, active)
select case mod(level, 7)
           when 0 then to_char(unistr('Soci\00e9t\00e9 G\00e9n\00e9rale ')) || level
           when 1 then to_char(unistr('B\00fcrgerb\00e4ckerei M\00fcller ')) || level
           else 'Customer ' || level
       end,
       case mod(level, 5) when 0 then null when 1 then 'Paris' when 2 then 'Lyon' when 3 then to_char(unistr('Z\00fcrich')) else 'New York' end,
       'customer' || level || '@example.com',
       case when mod(level, 9) = 0 then null else round(dbms_random.value(-500, 250000), 2) end,
       date '2020-01-01' + level * 3,
       case when mod(level, 11) = 0 then rpad('A long note that runs past the width of the column. ', 600, 'Lorem ipsum dolor sit amet. ') end,
       case when mod(level, 13) = 0 then 'N' else 'Y' end
from dual connect by level <= 300;

insert into ui_demo_product (product_id, label, unit_price, weight_kg, description)
select level,
       'Product ' || to_char(level, 'FM000') || case when mod(level, 4) = 0 then to_char(unistr(' \2013 \00e9dition limit\00e9e')) end,
       round(dbms_random.value(0.5, 9999), 4),
       case when mod(level, 6) = 0 then null else level / 7 end,
       case when mod(level, 3) = 0 then to_clob(rpad('Description ', 2000, 'text ')) end
from dual connect by level <= 60;

insert into ui_demo_order (customer_id, ordered_at, shipped_at, status)
select 1000 + mod(level * 7, 300),
       timestamp '2025-01-01 08:00:00' + numtodsinterval(level * 97, 'MINUTE'),
       case when mod(level, 4) = 0 then null
            else from_tz(timestamp '2025-01-02 10:00:00' + numtodsinterval(level * 97, 'MINUTE'), 'Europe/Paris') end,
       case mod(level, 4) when 0 then 'NEW' when 1 then 'SHIPPED' when 2 then 'DELIVERED' else 'CANCELLED' end
from dual connect by level <= 500;

insert into ui_demo_order_line (order_id, line_no, product_id, quantity, discount)
select o.order_id, l.line_no, 1 + mod(o.order_id * l.line_no, 60), l.line_no * 1.5,
       case when mod(o.order_id, 5) = 0 then 10 end
from ui_demo_order o cross join (select level line_no from dual connect by level <= 3) l;

commit;

create or replace view ui_demo_order_total as
select o.order_id, c.name customer, o.ordered_at, o.status,
       sum(l.quantity * p.unit_price * (1 - nvl(l.discount, 0) / 100)) total
from ui_demo_order o
join ui_demo_customer c on c.customer_id = o.customer_id
join ui_demo_order_line l on l.order_id = o.order_id
join ui_demo_product p on p.product_id = l.product_id
group by o.order_id, c.name, o.ordered_at, o.status;

create or replace type ui_demo_address as object (
    street  varchar2(100),
    city    varchar2(60),
    zip     varchar2(10)
);
/

create or replace synonym ui_demo_clients for ui_demo_customer;

create or replace function ui_demo_order_amount (p_order_id in number) return number is
    v_total number;
begin
    select total into v_total from ui_demo_order_total where order_id = p_order_id;
    return v_total;
exception
    when no_data_found then
        return 0;
end;
/

create or replace procedure ui_demo_ship_order (p_order_id in number) is
begin
    update ui_demo_order
       set status = 'SHIPPED', shipped_at = systimestamp
     where order_id = p_order_id and status = 'NEW';
end;
/

create or replace package ui_demo_orders is
    c_default_status constant varchar2(20) := 'NEW';

    function create_order (p_customer_id in number) return number;
    procedure add_line (p_order_id in number, p_product_id in number, p_quantity in number);
    procedure cancel (p_order_id in number);
end ui_demo_orders;
/

create or replace package body ui_demo_orders is
    function next_line_no (p_order_id in number) return number is
        v_line number;
    begin
        select nvl(max(line_no), 0) + 1 into v_line from ui_demo_order_line where order_id = p_order_id;
        return v_line;
    end;

    function create_order (p_customer_id in number) return number is
        v_id number;
    begin
        insert into ui_demo_order (customer_id, status) values (p_customer_id, c_default_status)
        returning order_id into v_id;
        return v_id;
    end;

    procedure add_line (p_order_id in number, p_product_id in number, p_quantity in number) is
        v_line constant number := next_line_no(p_order_id);
    begin
        insert into ui_demo_order_line (order_id, line_no, product_id, quantity)
        values (p_order_id, v_line, p_product_id, p_quantity);
    end;

    procedure cancel (p_order_id in number) is
    begin
        update ui_demo_order set status = 'CANCELLED' where order_id = p_order_id;
    end;
end ui_demo_orders;
/

create or replace trigger ui_demo_customer_bu
before update on ui_demo_customer
for each row
begin
    :new.email := lower(:new.email);
end;
/

-- Left invalid on purpose, so that the object tree and list show their "invalid" state.
whenever sqlerror continue
create or replace procedure ui_demo_broken is
begin
    update ui_demo_missing_table set x = 1;
end;
/
whenever sqlerror exit failure

begin
    dbms_stats.gather_schema_stats(user);
end;
/

select object_type, status, count(*) objects
from user_objects where object_name like 'UI\_DEMO%' escape '\'
group by object_type, status order by 1, 2;

exit
